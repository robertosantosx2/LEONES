//! Deterministic lexical baseline for recall; semantic scoring is a later experiment.
#![forbid(unsafe_code)]

use sgf_core::MemoryRecord;

/// A scored record and its auditable lexical overlap.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct RecallHit { pub record_id: u64, pub score: usize }

/// Counts exact, case-insensitive query-term matches in UTF-8 source payloads.
/// This is a baseline only; it does not claim semantic understanding.
#[must_use]
pub fn lexical_score(query: &str, record: &MemoryRecord) -> RecallHit {
    let text = String::from_utf8_lossy(&record.payload).to_lowercase();
    let score = query.split_whitespace().filter(|term| !term.is_empty())
        .filter(|term| text.contains(&term.to_lowercase())).count();
    RecallHit { record_id: record.id, score }
}

#[cfg(test)]
mod tests {
    use super::*;
    use sgf_core::{MemoryRecord, SessionId, TokenPosition, TokenRange};

    #[test]
    fn score_is_deterministic_and_case_insensitive() {
        let record = MemoryRecord::exact_source(9, SessionId::new("s").unwrap(),
            TokenRange::new(TokenPosition::new(0), TokenPosition::new(2)).unwrap(),
            b"Rust memory field".to_vec());
        assert_eq!(lexical_score("RUST field", &record).score, 2);
    }
}
