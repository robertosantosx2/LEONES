//! Synthetic attention baselines and payload accounting helpers.
#![forbid(unsafe_code)]

use sgf_core::{MemoryRecord, SgfError};
use sgf_field::RecentWindow;

/// Summary of memory retained by the exact-window baseline.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct WindowMetrics {
    pub records: usize,
    pub payload_bytes: usize,
}

/// Error metrics comparing an approximate output with a reference output.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct AttentionError {
    pub max_absolute_error: f64,
    pub mean_squared_error: f64,
}

/// Reports payload-only metrics; allocator and container overhead are intentionally excluded.
#[must_use]
pub fn measure_window(window: &RecentWindow) -> WindowMetrics {
    WindowMetrics {
        records: window.records().count(),
        payload_bytes: window.payload_bytes(),
    }
}

/// Computes the number of source bytes in a record set.
#[must_use]
pub fn source_bytes(records: &[MemoryRecord]) -> usize {
    records.iter().map(|record| record.payload.len()).sum()
}

/// Computes full, uncompressed softmax attention for small synthetic vector workloads.
pub fn full_attention(
    query: &[f32],
    keys: &[Vec<f32>],
    values: &[Vec<f32>],
) -> Result<Vec<f32>, SgfError> {
    if keys.is_empty() || keys.len() != values.len() || query.is_empty() {
        return Err(SgfError::InvalidInput("attention inputs must be non-empty and aligned"));
    }
    let value_dimension = values[0].len();
    if value_dimension == 0
        || keys.iter().any(|key| key.len() != query.len())
        || values.iter().any(|value| value.len() != value_dimension)
    {
        return Err(SgfError::InvalidInput("attention vector dimensions are inconsistent"));
    }
    if query.iter().chain(keys.iter().flatten()).chain(values.iter().flatten())
        .any(|value| !value.is_finite())
    {
        return Err(SgfError::InvalidInput("attention input contains a non-finite value"));
    }

    let logits = keys.iter().map(|key| {
        query.iter().zip(key).map(|(left, right)|
            f64::from(*left) * f64::from(*right)).sum::<f64>()
    }).collect::<Vec<_>>();
    let maximum = logits.iter().copied().fold(f64::NEG_INFINITY, f64::max);
    let weights = logits.iter().map(|logit| (logit - maximum).exp()).collect::<Vec<_>>();
    let denominator = weights.iter().sum::<f64>();
    if !denominator.is_finite() || denominator == 0.0 {
        return Err(SgfError::InvalidInput("attention normalization is not finite"));
    }

    let mut output = vec![0.0_f64; value_dimension];
    for (value, weight) in values.iter().zip(weights) {
        for (sum, component) in output.iter_mut().zip(value) {
            *sum += (weight / denominator) * f64::from(*component);
        }
    }
    Ok(output.into_iter().map(|value| value as f32).collect())
}

/// Computes max absolute error and mean squared error for equal-length vectors.
pub fn attention_error(reference: &[f32], candidate: &[f32]) -> Result<AttentionError, SgfError> {
    if reference.is_empty() || reference.len() != candidate.len() {
        return Err(SgfError::InvalidInput("attention outputs must be non-empty and equal length"));
    }
    if reference.iter().chain(candidate).any(|value| !value.is_finite()) {
        return Err(SgfError::InvalidInput("attention output contains a non-finite value"));
    }
    let mut maximum = 0.0_f64;
    let mut squared_sum = 0.0_f64;
    for (expected, actual) in reference.iter().zip(candidate) {
        let difference = f64::from(*expected) - f64::from(*actual);
        maximum = maximum.max(difference.abs());
        squared_sum += difference * difference;
    }
    Ok(AttentionError {
        max_absolute_error: maximum,
        mean_squared_error: squared_sum / reference.len() as f64,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn full_attention_is_mean_when_all_keys_are_identical() {
        let output = full_attention(
            &[0.25],
            &[vec![2.0], vec![2.0]],
            &[vec![2.0], vec![4.0]],
        ).unwrap();
        assert!((output[0] - 3.0).abs() < 1e-6);
    }

    #[test]
    fn attention_error_reports_expected_metrics() {
        let error = attention_error(&[1.0, 3.0], &[2.0, 1.0]).unwrap();
        assert_eq!(error.max_absolute_error, 2.0);
        assert_eq!(error.mean_squared_error, 2.5);
    }

    #[test]
    fn identical_key_field_matches_full_attention() {
        use sgf_core::{SessionId, TokenPosition, TokenRange};
        use sgf_field::{MergeWeights, Provenance, SemanticField, TokenObservation};

        let mut field = SemanticField::new(1, 1, 1, MergeWeights::default()).unwrap();
        for (record_id, position, value) in [(1, 0, 2.0), (2, 1, 4.0)] {
            field.ingest(TokenObservation {
                key: vec![2.0],
                value: vec![value],
                position: TokenPosition::new(position),
                provenance: Provenance {
                    record_id,
                    session: SessionId::new("bench").unwrap(),
                    range: TokenRange::new(TokenPosition::new(position), TokenPosition::new(position + 1)).unwrap(),
                },
            }).unwrap();
        }
        let reference = full_attention(&[0.5], &[vec![2.0], vec![2.0]], &[vec![2.0], vec![4.0]]).unwrap();
        let candidate = field.attend(&[0.5]).unwrap();
        let error = attention_error(&reference, &candidate).unwrap();
        assert!(error.max_absolute_error < 1e-6);
        assert!(error.mean_squared_error < 1e-12);
    }

    #[test]
    fn rejects_inconsistent_attention_dimensions() {
        assert!(full_attention(&[1.0, 2.0], &[vec![1.0]], &[vec![1.0, 2.0]]).is_err());
    }
}
