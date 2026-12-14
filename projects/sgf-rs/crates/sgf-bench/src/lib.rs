//! Small deterministic workload helpers; not a substitute for an inference benchmark.
#![forbid(unsafe_code)]

use sgf_core::MemoryRecord;
use sgf_field::RecentWindow;

/// Summary of memory retained by the exact-window baseline.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct WindowMetrics { pub records: usize, pub payload_bytes: usize }

/// Reports payload-only metrics; allocator and container overhead are intentionally excluded.
#[must_use]
pub fn measure_window(window: &RecentWindow) -> WindowMetrics {
    WindowMetrics { records: window.records().count(), payload_bytes: window.payload_bytes() }
}

/// Computes the number of source bytes in a record set.
#[must_use]
pub fn source_bytes(records: &[MemoryRecord]) -> usize {
    records.iter().map(|record| record.payload.len()).sum()
}
