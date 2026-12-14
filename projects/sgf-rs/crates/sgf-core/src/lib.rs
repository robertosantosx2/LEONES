//! Core domain types and invariants for the independent SGF-RS implementation.
#![forbid(unsafe_code)]

use std::fmt;

/// Stable identifier for a conversation or memory stream.
#[derive(Clone, Debug, Eq, Hash, Ord, PartialEq, PartialOrd)]
pub struct SessionId(String);

impl SessionId {
    /// Creates an identifier after validating that it is non-empty and bounded.
    pub fn new(value: impl Into<String>) -> Result<Self, SgfError> {
        let value = value.into();
        if value.is_empty() || value.len() > 256 || value.chars().any(char::is_control) {
            return Err(SgfError::InvalidInput("invalid session identifier"));
        }
        Ok(Self(value))
    }

    /// Returns the identifier as text.
    #[must_use]
    pub fn as_str(&self) -> &str { &self.0 }
}

/// Absolute token position within a session.
#[derive(Clone, Copy, Debug, Eq, Ord, PartialEq, PartialOrd)]
pub struct TokenPosition(u64);

impl TokenPosition {
    /// Creates a token position.
    #[must_use]
    pub const fn new(value: u64) -> Self { Self(value) }

    /// Returns the numeric position.
    #[must_use]
    pub const fn get(self) -> u64 { self.0 }
}

/// Half-open token range [start, end).
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct TokenRange { start: TokenPosition, end: TokenPosition }

impl TokenRange {
    /// Creates a non-empty range.
    pub fn new(start: TokenPosition, end: TokenPosition) -> Result<Self, SgfError> {
        if start >= end { return Err(SgfError::InvalidInput("token range must be non-empty")); }
        Ok(Self { start, end })
    }

    /// First included position.
    #[must_use]
    pub const fn start(self) -> TokenPosition { self.start }

    /// First excluded position.
    #[must_use]
    pub const fn end(self) -> TokenPosition { self.end }

    /// Number of token positions in the range.
    #[must_use]
    pub const fn len(self) -> u64 { self.end.0 - self.start.0 }
}

/// Fidelity class; approximate representations must never masquerade as originals.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Fidelity { ExactSource, ExactKv, ApproxReconstructed, SemanticSummary }

/// An immutable source record with provenance.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct MemoryRecord {
    pub id: u64,
    pub session: SessionId,
    pub range: TokenRange,
    pub payload: Vec<u8>,
    pub fidelity: Fidelity,
}

impl MemoryRecord {
    /// Constructs an exact source record.
    pub fn exact_source(id: u64, session: SessionId, range: TokenRange, payload: Vec<u8>) -> Self {
        Self { id, session, range, payload, fidelity: Fidelity::ExactSource }
    }
}

/// Recoverable errors exposed by SGF-RS crates.
#[derive(Debug)]
pub enum SgfError {
    /// Invalid caller-provided value.
    InvalidInput(&'static str),
    /// Persistence or operating-system failure.
    Io(std::io::Error),
    /// Stored data is malformed or fails integrity validation.
    CorruptData(&'static str),
}

impl fmt::Display for SgfError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidInput(message) | Self::CorruptData(message) => f.write_str(message),
            Self::Io(error) => write!(f, "I/O error: {error}"),
        }
    }
}

impl std::error::Error for SgfError {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        if let Self::Io(error) = self { Some(error) } else { None }
    }
}

impl From<std::io::Error> for SgfError {
    fn from(value: std::io::Error) -> Self { Self::Io(value) }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rejects_empty_ranges() {
        assert!(TokenRange::new(TokenPosition::new(4), TokenPosition::new(4)).is_err());
    }

    #[test]
    fn range_is_half_open() {
        let range = TokenRange::new(TokenPosition::new(2), TokenPosition::new(7)).unwrap();
        assert_eq!(range.len(), 5);
    }
}
