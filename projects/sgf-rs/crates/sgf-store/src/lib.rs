//! Append-only exact-source store with versioned framing and checksums.
#![forbid(unsafe_code)]

use std::fs::{File, OpenOptions};
use std::io::{Read, Seek, SeekFrom, Write};
use std::path::Path;
use sgf_core::{Fidelity, MemoryRecord, SgfError, SessionId, TokenPosition, TokenRange};

const MAGIC: &[u8; 8] = b"SGFRS001";
const MAX_FIELD: usize = 64 * 1024 * 1024;

/// Durable append-only record store. A partial trailing frame is reported as corruption.
pub struct OrbitalStore { file: File }

impl OrbitalStore {
    /// Opens or creates a store. Existing content is validated before appending.
    pub fn open(path: impl AsRef<Path>) -> Result<Self, SgfError> {
        let path = path.as_ref();
        let mut file = OpenOptions::new().read(true).write(true).create(true).truncate(false).open(path)?;
        if file.metadata()?.len() == 0 {
            file.write_all(MAGIC)?;
            file.sync_all()?;
        } else {
            let mut magic = [0_u8; 8];
            file.read_exact(&mut magic)?;
            if &magic != MAGIC { return Err(SgfError::CorruptData("unknown SGF store header")); }
            Self::validate_frames(&mut file)?;
        }
        file.seek(SeekFrom::End(0))?;
        Ok(Self { file })
    }

    /// Appends a record and syncs it to the underlying filesystem.
    pub fn append(&mut self, record: &MemoryRecord) -> Result<(), SgfError> {
        let session = record.session.as_str().as_bytes();
        if session.len() > 256 || record.payload.len() > MAX_FIELD {
            return Err(SgfError::InvalidInput("record field exceeds storage limit"));
        }
        let mut body = Vec::with_capacity(8 + 8 + 8 + 2 + session.len() + 1 + record.payload.len());
        body.extend_from_slice(&record.id.to_le_bytes());
        body.extend_from_slice(&record.range.start().get().to_le_bytes());
        body.extend_from_slice(&record.range.end().get().to_le_bytes());
        body.extend_from_slice(&(session.len() as u16).to_le_bytes());
        body.extend_from_slice(session);
        body.push(match record.fidelity {
            Fidelity::ExactSource => 0, Fidelity::ExactKv => 1,
            Fidelity::ApproxReconstructed => 2, Fidelity::SemanticSummary => 3,
        });
        body.extend_from_slice(&(record.payload.len() as u32).to_le_bytes());
        body.extend_from_slice(&record.payload);
        let checksum = checksum32(&body);
        self.file.write_all(&(body.len() as u32).to_le_bytes())?;
        self.file.write_all(&body)?;
        self.file.write_all(&checksum.to_le_bytes())?;
        self.file.sync_data()?;
        Ok(())
    }

    /// Reads all records in append order.
    pub fn read_all(&mut self) -> Result<Vec<MemoryRecord>, SgfError> {
        self.file.seek(SeekFrom::Start(8))?;
        let mut records = Vec::new();
        loop {
            let mut length = [0_u8; 4];
            let read = self.file.read(&mut length[..1])?;
            if read == 0 { break; }
            self.file.read_exact(&mut length[1..])
                .map_err(|_| SgfError::CorruptData("truncated frame length"))?;
            let size = u32::from_le_bytes(length) as usize;
            if size > MAX_FIELD + 1024 { return Err(SgfError::CorruptData("frame exceeds maximum size")); }
            let mut body = vec![0; size];
            self.file.read_exact(&mut body)?;
            let mut checksum = [0_u8; 4];
            self.file.read_exact(&mut checksum)?;
            if checksum32(&body) != u32::from_le_bytes(checksum) {
                return Err(SgfError::CorruptData("record checksum mismatch"));
            }
            records.push(decode_record(&body)?);
        }
        self.file.seek(SeekFrom::End(0))?;
        Ok(records)
    }

    fn validate_frames(file: &mut File) -> Result<(), SgfError> {
        file.seek(SeekFrom::Start(8))?;
        let mut offset = 8_u64;
        let length = file.metadata()?.len();
        while offset < length {
            let mut prefix = [0_u8; 4];
            file.read_exact(&mut prefix).map_err(|_| SgfError::CorruptData("truncated frame length"))?;
            let size = u32::from_le_bytes(prefix) as usize;
            if size > MAX_FIELD + 1024 { return Err(SgfError::CorruptData("frame exceeds maximum size")); }
            let mut body = vec![0; size];
            file.read_exact(&mut body).map_err(|_| SgfError::CorruptData("truncated frame body"))?;
            let mut checksum = [0_u8; 4];
            file.read_exact(&mut checksum).map_err(|_| SgfError::CorruptData("truncated checksum"))?;
            if checksum32(&body) != u32::from_le_bytes(checksum) { return Err(SgfError::CorruptData("record checksum mismatch")); }
            decode_record(&body)?;
            offset += 4 + size as u64 + 4;
        }
        if offset != length { return Err(SgfError::CorruptData("misaligned store tail")); }
        Ok(())
    }
}

fn checksum32(bytes: &[u8]) -> u32 {
    // FNV-1a is an accidental-corruption check, not a cryptographic authenticity primitive.
    bytes.iter().fold(0x811c9dc5_u32, |hash, byte| (hash ^ u32::from(*byte)).wrapping_mul(0x01000193))
}

fn take<const N: usize>(bytes: &[u8], cursor: &mut usize) -> Result<[u8; N], SgfError> {
    let end = cursor.checked_add(N).ok_or(SgfError::CorruptData("field offset overflow"))?;
    let slice = bytes.get(*cursor..end).ok_or(SgfError::CorruptData("truncated record field"))?;
    *cursor = end;
    let mut result = [0; N];
    result.copy_from_slice(slice);
    Ok(result)
}

fn decode_record(body: &[u8]) -> Result<MemoryRecord, SgfError> {
    let mut cursor = 0;
    let id = u64::from_le_bytes(take(body, &mut cursor)?);
    let start = u64::from_le_bytes(take(body, &mut cursor)?);
    let end = u64::from_le_bytes(take(body, &mut cursor)?);
    let session_len = u16::from_le_bytes(take(body, &mut cursor)?) as usize;
    let session_end = cursor.checked_add(session_len).ok_or(SgfError::CorruptData("session offset overflow"))?;
    let session = std::str::from_utf8(body.get(cursor..session_end).ok_or(SgfError::CorruptData("truncated session"))?)
        .map_err(|_| SgfError::CorruptData("session is not UTF-8"))?;
    cursor = session_end;
    let fidelity = match take::<1>(body, &mut cursor)?[0] {
        0 => Fidelity::ExactSource, 1 => Fidelity::ExactKv,
        2 => Fidelity::ApproxReconstructed, 3 => Fidelity::SemanticSummary,
        _ => return Err(SgfError::CorruptData("unknown fidelity value")),
    };
    let payload_len = u32::from_le_bytes(take(body, &mut cursor)?) as usize;
    let payload_end = cursor.checked_add(payload_len).ok_or(SgfError::CorruptData("payload offset overflow"))?;
    let payload = body.get(cursor..payload_end).ok_or(SgfError::CorruptData("truncated payload"))?.to_vec();
    if payload_end != body.len() { return Err(SgfError::CorruptData("unexpected trailing record bytes")); }
    let range = TokenRange::new(TokenPosition::new(start), TokenPosition::new(end))
        .map_err(|_| SgfError::CorruptData("invalid token range"))?;
    let session = SessionId::new(session)
        .map_err(|_| SgfError::CorruptData("invalid session identifier"))?;
    Ok(MemoryRecord { id, session, range, payload, fidelity })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn path() -> std::path::PathBuf {
        std::env::temp_dir().join(format!("sgf-rs-{}-{}.db", std::process::id(),
            SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_nanos()))
    }

    #[test]
    fn round_trip_and_reopen() {
        let path = path();
        let record = MemoryRecord::exact_source(7, SessionId::new("session-a").unwrap(),
            TokenRange::new(TokenPosition::new(10), TokenPosition::new(13)).unwrap(), b"exact text".to_vec());
        {
            let mut store = OrbitalStore::open(&path).unwrap();
            store.append(&record).unwrap();
        }
        let mut store = OrbitalStore::open(&path).unwrap();
        assert_eq!(store.read_all().unwrap(), vec![record]);
        drop(store);
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn rejects_truncated_frame_tail() {
        let path = path();
        let record = MemoryRecord::exact_source(
            3,
            SessionId::new("tail-test").unwrap(),
            TokenRange::new(TokenPosition::new(0), TokenPosition::new(1)).unwrap(),
            b"payload".to_vec(),
        );
        let mut store = OrbitalStore::open(&path).unwrap();
        store.append(&record).unwrap();
        drop(store);
        let length = std::fs::metadata(&path).unwrap().len();
        let file = OpenOptions::new().write(true).open(&path).unwrap();
        file.set_len(length - 2).unwrap();
        drop(file);
        assert!(matches!(OrbitalStore::open(&path), Err(SgfError::CorruptData(_))));
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn detects_corrupted_payload() {
        let path = path();
        let record = MemoryRecord::exact_source(1, SessionId::new("s").unwrap(),
            TokenRange::new(TokenPosition::new(0), TokenPosition::new(1)).unwrap(), vec![1, 2, 3]);
        let mut store = OrbitalStore::open(&path).unwrap();
        store.append(&record).unwrap();
        drop(store);
        let mut bytes = std::fs::read(&path).unwrap();
        let last = bytes.len() - 5;
        bytes[last] ^= 0xff;
        std::fs::write(&path, bytes).unwrap();
        assert!(matches!(OrbitalStore::open(&path), Err(SgfError::CorruptData(_))));
        std::fs::remove_file(path).unwrap();
    }
}
