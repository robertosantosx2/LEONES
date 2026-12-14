//! Bounded exact recent-window primitive. Semantic aggregation is intentionally separate.
#![forbid(unsafe_code)]

use std::collections::VecDeque;
use sgf_core::{MemoryRecord, SgfError, TokenPosition};

/// FIFO exact-source window bounded by record count and payload bytes.
#[derive(Debug)]
pub struct RecentWindow {
    max_records: usize,
    max_bytes: usize,
    bytes: usize,
    records: VecDeque<MemoryRecord>,
}

impl RecentWindow {
    /// Creates an empty window. Both limits must be positive.
    pub fn new(max_records: usize, max_bytes: usize) -> Result<Self, SgfError> {
        if max_records == 0 || max_bytes == 0 {
            return Err(SgfError::InvalidInput("window limits must be positive"));
        }
        Ok(Self { max_records, max_bytes, bytes: 0, records: VecDeque::new() })
    }

    /// Adds a record and evicts oldest records until both limits hold.
    /// Oversized records are rejected without mutating the window.
    pub fn push(&mut self, record: MemoryRecord) -> Result<Vec<MemoryRecord>, SgfError> {
        if record.payload.len() > self.max_bytes {
            return Err(SgfError::InvalidInput("record exceeds recent-window byte budget"));
        }
        let mut evicted = Vec::new();
        self.bytes += record.payload.len();
        self.records.push_back(record);
        while self.records.len() > self.max_records || self.bytes > self.max_bytes {
            if let Some(oldest) = self.records.pop_front() {
                self.bytes -= oldest.payload.len();
                evicted.push(oldest);
            }
        }
        Ok(evicted)
    }

    /// Current exact records in insertion order.
    #[must_use]
    pub fn records(&self) -> impl Iterator<Item = &MemoryRecord> { self.records.iter() }

    /// Current payload bytes, excluding allocator overhead.
    #[must_use]
    pub const fn payload_bytes(&self) -> usize { self.bytes }

    /// Whether no records are resident.
    #[must_use]
    pub fn is_empty(&self) -> bool { self.records.is_empty() }

    /// Most recent token position, if available.
    #[must_use]
    pub fn latest_position(&self) -> Option<TokenPosition> {
        self.records.back().map(|record| record.range.end())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use sgf_core::{SessionId, TokenPosition, TokenRange};

    fn record(id: u64, bytes: usize) -> MemoryRecord {
        MemoryRecord::exact_source(id, SessionId::new("test").unwrap(),
            TokenRange::new(TokenPosition::new(id * 2), TokenPosition::new(id * 2 + 1)).unwrap(),
            vec![id as u8; bytes])
    }

    #[test]
    fn evicts_oldest_to_respect_both_limits() {
        let mut window = RecentWindow::new(2, 5).unwrap();
        assert!(window.push(record(1, 3)).unwrap().is_empty());
        let evicted = window.push(record(2, 3)).unwrap();
        assert_eq!(evicted.len(), 1);
        assert_eq!(evicted[0].id, 1);
        assert_eq!(window.payload_bytes(), 3);
    }

    #[test]
    fn rejects_oversized_record_without_mutation() {
        let mut window = RecentWindow::new(2, 4).unwrap();
        assert!(window.push(record(1, 5)).is_err());
        assert!(window.is_empty());
    }
}
