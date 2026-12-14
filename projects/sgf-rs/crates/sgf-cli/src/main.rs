//! Minimal CLI for ingesting exact source records and inspecting an orbital store.
#![forbid(unsafe_code)]

use std::env;
use std::process::ExitCode;
use sgf_core::{MemoryRecord, SessionId, TokenPosition, TokenRange};
use sgf_store::OrbitalStore;

fn required(args: &mut impl Iterator<Item = String>, name: &str) -> Result<String, Box<dyn std::error::Error>> {
    args.next().ok_or_else(|| format!("missing {name}").into())
}

fn run() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = env::args().skip(1);
    match args.next().as_deref() {
        Some("inspect") => {
            let path = required(&mut args, "store path")?;
            let mut store = OrbitalStore::open(path)?;
            let records = store.read_all()?;
            let bytes: usize = records.iter().map(|record| record.payload.len()).sum();
            println!("records={} payload_bytes={}", records.len(), bytes);
            for record in records {
                println!(
                    "id={} session={} range=[{}, {}) fidelity={:?} payload_bytes={}",
                    record.id,
                    record.session.as_str(),
                    record.range.start().get(),
                    record.range.end().get(),
                    record.fidelity,
                    record.payload.len()
                );
            }
        }
        Some("put") => {
            let path = required(&mut args, "store path")?;
            let session = SessionId::new(required(&mut args, "session id")?)?;
            let id = required(&mut args, "record id")?.parse::<u64>()?;
            let start = required(&mut args, "token start")?.parse::<u64>()?;
            let end = required(&mut args, "token end")?.parse::<u64>()?;
            let payload = required(&mut args, "text payload")?.into_bytes();
            if args.next().is_some() {
                return Err("payload must be supplied as one quoted argument".into());
            }
            let range = TokenRange::new(TokenPosition::new(start), TokenPosition::new(end))?;
            let record = MemoryRecord::exact_source(id, session, range, payload);
            let mut store = OrbitalStore::open(path)?;
            store.append(&record)?;
            println!("stored record_id={} payload_bytes={}", id, record.payload.len());
        }
        _ => {
            return Err(
                "usage: sgf inspect <store-path> | sgf put <store-path> <session> <id> <start> <end> <quoted-text>"
                    .into(),
            );
        }
    }
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("sgf: {error}");
            ExitCode::FAILURE
        }
    }
}
