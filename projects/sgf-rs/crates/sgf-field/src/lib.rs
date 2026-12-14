//! Bounded exact recent window and an experimental vector semantic field.
//!
//! The vector field is a clean-room approximation primitive, not a model-specific
//! attention implementation. Input vectors must be supplied by a future runtime adapter.
#![forbid(unsafe_code)]

use std::collections::VecDeque;
use sgf_core::{MemoryRecord, SgfError, SessionId, TokenPosition, TokenRange};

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
        self.bytes = self.bytes.saturating_add(record.payload.len());
        self.records.push_back(record);
        while self.records.len() > self.max_records || self.bytes > self.max_bytes {
            if let Some(oldest) = self.records.pop_front() {
                self.bytes -= oldest.payload.len();
                evicted.push(oldest);
            }
        }
        Ok(evicted)
    }

    /// Iterates over retained records in insertion order.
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

/// Source reference retained by an aggregated well.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Provenance {
    pub record_id: u64,
    pub session: SessionId,
    pub range: TokenRange,
}

/// One pre-position-encoding key/value observation supplied by a runtime adapter.
#[derive(Clone, Debug, PartialEq)]
pub struct TokenObservation {
    pub key: Vec<f32>,
    pub value: Vec<f32>,
    pub position: TokenPosition,
    pub provenance: Provenance,
}

/// Non-negative weights for the deterministic merge-cost function.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MergeWeights {
    pub key_distance: f64,
    pub value_distance: f64,
    pub accumulated_dispersion: f64,
    pub relative_position_gap: f64,
}

impl Default for MergeWeights {
    fn default() -> Self {
        Self {
            key_distance: 1.0,
            value_distance: 0.25,
            accumulated_dispersion: 0.5,
            relative_position_gap: 0.05,
        }
    }
}

/// A resident aggregate representing one or more source observations.
#[derive(Clone, Debug, PartialEq)]
pub struct Well {
    key_centroid: Vec<f32>,
    value_centroid: Vec<f32>,
    mass: u64,
    representative_position: u64,
    key_variance: f64,
    value_variance: f64,
    provenance: Vec<Provenance>,
}

impl Well {
    /// Number of source observations represented by this well.
    #[must_use]
    pub const fn mass(&self) -> u64 { self.mass }

    /// Representative token position, computed as a mass-weighted mean.
    #[must_use]
    pub const fn representative_position(&self) -> u64 { self.representative_position }

    /// Mean squared key distance from represented observations to the centroid.
    #[must_use]
    pub const fn key_variance(&self) -> f64 { self.key_variance }

    /// Mean squared value distance from represented observations to the centroid.
    #[must_use]
    pub const fn value_variance(&self) -> f64 { self.value_variance }

    /// Key centroid in the input (pre-RoPE, if applicable) vector space.
    #[must_use]
    pub fn key_centroid(&self) -> &[f32] { &self.key_centroid }

    /// Value centroid.
    #[must_use]
    pub fn value_centroid(&self) -> &[f32] { &self.value_centroid }

    /// Original source references represented by this well.
    #[must_use]
    pub fn provenance(&self) -> &[Provenance] { &self.provenance }

    /// Query dot centroid plus log mass, the standard multiplicity correction.
    pub fn logit(&self, query: &[f32]) -> Result<f64, SgfError> {
        if query.len() != self.key_centroid.len() {
            return Err(SgfError::InvalidInput("query dimension does not match key dimension"));
        }
        if query.iter().any(|value| !value.is_finite()) {
            return Err(SgfError::InvalidInput("query contains a non-finite value"));
        }
        let dot = query.iter().zip(&self.key_centroid)
            .map(|(left, right)| f64::from(*left) * f64::from(*right)).sum::<f64>();
        Ok(dot + (self.mass as f64).ln())
    }
}

/// Result of a deterministic pairwise merge.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MergeEvent {
    pub left_mass: u64,
    pub right_mass: u64,
    pub merged_mass: u64,
    pub cost: f64,
}

/// Fixed-capacity vector field with auditable provenance and deterministic merges.
#[derive(Debug)]
pub struct SemanticField {
    max_slots: usize,
    key_dimension: usize,
    value_dimension: usize,
    weights: MergeWeights,
    wells: Vec<Well>,
}

impl SemanticField {
    /// Creates an empty field with fixed slot capacity and vector dimensions.
    pub fn new(
        max_slots: usize,
        key_dimension: usize,
        value_dimension: usize,
        weights: MergeWeights,
    ) -> Result<Self, SgfError> {
        if max_slots == 0 || key_dimension == 0 || value_dimension == 0 {
            return Err(SgfError::InvalidInput("field capacity and vector dimensions must be positive"));
        }
        let coefficients = [
            weights.key_distance,
            weights.value_distance,
            weights.accumulated_dispersion,
            weights.relative_position_gap,
        ];
        if coefficients.iter().any(|weight| !weight.is_finite() || *weight < 0.0) {
            return Err(SgfError::InvalidInput("merge weights must be finite and non-negative"));
        }
        Ok(Self { max_slots, key_dimension, value_dimension, weights, wells: Vec::new() })
    }

    /// Current wells in deterministic storage order.
    #[must_use]
    pub fn wells(&self) -> &[Well] { &self.wells }

    /// Number of occupied slots.
    #[must_use]
    pub fn len(&self) -> usize { self.wells.len() }

    /// Whether the field contains no wells.
    #[must_use]
    pub fn is_empty(&self) -> bool { self.wells.is_empty() }

    /// Configured resident slot capacity.
    #[must_use]
    pub const fn capacity(&self) -> usize { self.max_slots }

    /// Inserts one observation and merges the lowest-cost pair if capacity is exceeded.
    pub fn ingest(&mut self, observation: TokenObservation) -> Result<Option<MergeEvent>, SgfError> {
        if observation.key.len() != self.key_dimension
            || observation.value.len() != self.value_dimension
        {
            return Err(SgfError::InvalidInput("observation vector dimension mismatch"));
        }
        if observation.key.iter().chain(&observation.value).any(|value| !value.is_finite()) {
            return Err(SgfError::InvalidInput("observation contains a non-finite value"));
        }

        self.wells.push(Well {
            key_centroid: observation.key,
            value_centroid: observation.value,
            mass: 1,
            representative_position: observation.position.get(),
            key_variance: 0.0,
            value_variance: 0.0,
            provenance: vec![observation.provenance],
        });

        if self.wells.len() <= self.max_slots { return Ok(None); }
        let (left, right, cost) = self.lowest_cost_pair();
        let event = self.merge_pair(left, right, cost)?;
        Ok(Some(event))
    }

    /// Computes approximate attention over resident wells using stable softmax.
    /// This is a mathematical reference, not a fused or architecture-specific kernel.
    pub fn attend(&self, query: &[f32]) -> Result<Vec<f32>, SgfError> {
        if query.len() != self.key_dimension {
            return Err(SgfError::InvalidInput("query dimension does not match key dimension"));
        }
        if query.iter().any(|value| !value.is_finite()) {
            return Err(SgfError::InvalidInput("query contains a non-finite value"));
        }
        if self.wells.is_empty() {
            return Err(SgfError::InvalidInput("cannot attend over an empty field"));
        }

        let logits = self.wells.iter().map(|well| well.logit(query)).collect::<Result<Vec<_>, _>>()?;
        let maximum = logits.iter().copied().fold(f64::NEG_INFINITY, f64::max);
        let weights = logits.iter().map(|logit| (logit - maximum).exp()).collect::<Vec<_>>();
        let denominator = weights.iter().sum::<f64>();
        if !denominator.is_finite() || denominator == 0.0 {
            return Err(SgfError::InvalidInput("attention normalization is not finite"));
        }

        let mut output = vec![0.0_f64; self.value_dimension];
        for (well, weight) in self.wells.iter().zip(weights) {
            let normalized = weight / denominator;
            for (output_value, value) in output.iter_mut().zip(&well.value_centroid) {
                *output_value += normalized * f64::from(*value);
            }
        }
        Ok(output.into_iter().map(|value| value as f32).collect())
    }

    fn lowest_cost_pair(&self) -> (usize, usize, f64) {
        let mut best = (0, 1, f64::INFINITY);
        for left in 0..self.wells.len() {
            for right in (left + 1)..self.wells.len() {
                let cost = self.merge_cost(&self.wells[left], &self.wells[right]);
                if cost < best.2 { best = (left, right, cost); }
            }
        }
        best
    }

    fn merge_cost(&self, left: &Well, right: &Well) -> f64 {
        let key_distance = mean_squared_distance(&left.key_centroid, &right.key_centroid);
        let value_distance = mean_squared_distance(&left.value_centroid, &right.value_centroid);
        let position_gap = left.representative_position.abs_diff(right.representative_position) as f64;
        let position_scale = 1.0 + left.representative_position.max(right.representative_position) as f64;
        self.weights.key_distance * key_distance
            + self.weights.value_distance * value_distance
            + self.weights.accumulated_dispersion * (left.key_variance + right.key_variance + left.value_variance + right.value_variance)
            + self.weights.relative_position_gap * (position_gap / position_scale)
    }

    fn merge_pair(&mut self, left_index: usize, right_index: usize, cost: f64) -> Result<MergeEvent, SgfError> {
        let left = self.wells[left_index].clone();
        let right = self.wells[right_index].clone();
        let mass = left.mass.checked_add(right.mass)
            .ok_or(SgfError::InvalidInput("well mass overflow"))?;
        let left_weight = left.mass as f64 / mass as f64;
        let right_weight = right.mass as f64 / mass as f64;

        let key_centroid = weighted_mean(&left.key_centroid, &right.key_centroid, left_weight, right_weight);
        let value_centroid = weighted_mean(&left.value_centroid, &right.value_centroid, left_weight, right_weight);
        let key_variance = pooled_variance(left.key_variance, right.key_variance,
            mean_squared_distance(&left.key_centroid, &right.key_centroid), left.mass, right.mass, mass);
        let value_variance = pooled_variance(left.value_variance, right.value_variance,
            mean_squared_distance(&left.value_centroid, &right.value_centroid), left.mass, right.mass, mass);
        let position_numerator = u128::from(left.representative_position) * u128::from(left.mass)
            + u128::from(right.representative_position) * u128::from(right.mass);
        let representative_position = (position_numerator / u128::from(mass)) as u64;

        let mut provenance = left.provenance;
        provenance.extend(right.provenance);
        provenance.sort_by_key(|source| (source.range.start().get(), source.record_id));

        self.wells[left_index] = Well {
            key_centroid, value_centroid, mass, representative_position,
            key_variance, value_variance, provenance,
        };
        self.wells.remove(right_index);
        Ok(MergeEvent {
            left_mass: left.mass,
            right_mass: right.mass,
            merged_mass: mass,
            cost,
        })
    }
}

fn mean_squared_distance(left: &[f32], right: &[f32]) -> f64 {
    left.iter().zip(right).map(|(a, b)| {
        let difference = f64::from(*a) - f64::from(*b);
        difference * difference
    }).sum::<f64>() / left.len() as f64
}

fn weighted_mean(left: &[f32], right: &[f32], left_weight: f64, right_weight: f64) -> Vec<f32> {
    left.iter().zip(right).map(|(a, b)| {
        (f64::from(*a) * left_weight + f64::from(*b) * right_weight) as f32
    }).collect()
}

fn pooled_variance(
    left_variance: f64,
    right_variance: f64,
    centroid_distance: f64,
    left_mass: u64,
    right_mass: u64,
    total_mass: u64,
) -> f64 {
    let total = total_mass as f64;
    let left = left_mass as f64;
    let right = right_mass as f64;
    (left * left_variance + right * right_variance) / total
        + (left * right / (total * total)) * centroid_distance
}

#[cfg(test)]
mod tests {
    use super::*;

    fn source(record_id: u64, position: u64) -> Provenance {
        Provenance {
            record_id,
            session: SessionId::new("test-session").unwrap(),
            range: TokenRange::new(TokenPosition::new(position), TokenPosition::new(position + 1)).unwrap(),
        }
    }

    fn observation(record_id: u64, position: u64, key: f32, value: f32) -> TokenObservation {
        TokenObservation {
            key: vec![key],
            value: vec![value],
            position: TokenPosition::new(position),
            provenance: source(record_id, position),
        }
    }

    #[test]
    fn exact_window_evicts_oldest_to_respect_both_limits() {
        let mut window = RecentWindow::new(2, 5).unwrap();
        let make_record = |id: u64, bytes: usize| MemoryRecord::exact_source(
            id,
            SessionId::new("test").unwrap(),
            TokenRange::new(TokenPosition::new(id * 2), TokenPosition::new(id * 2 + 1)).unwrap(),
            vec![id as u8; bytes],
        );
        assert!(window.push(make_record(1, 3)).unwrap().is_empty());
        let evicted = window.push(make_record(2, 3)).unwrap();
        assert_eq!(evicted.len(), 1);
        assert_eq!(evicted[0].id, 1);
        assert_eq!(window.payload_bytes(), 3);
    }

    #[test]
    fn rejects_oversized_recent_record_without_mutation() {
        let mut window = RecentWindow::new(2, 4).unwrap();
        let record = MemoryRecord::exact_source(
            1, SessionId::new("test").unwrap(),
            TokenRange::new(TokenPosition::new(0), TokenPosition::new(1)).unwrap(),
            vec![0; 5],
        );
        assert!(window.push(record).is_err());
        assert!(window.is_empty());
    }

    #[test]
    fn field_merges_lowest_cost_pair_and_preserves_provenance() {
        let mut field = SemanticField::new(2, 1, 1, MergeWeights::default()).unwrap();
        assert!(field.ingest(observation(1, 10, 0.0, 1.0)).unwrap().is_none());
        assert!(field.ingest(observation(2, 11, 0.1, 3.0)).unwrap().is_none());
        let event = field.ingest(observation(3, 90, 8.0, 9.0)).unwrap().unwrap();
        assert_eq!(field.len(), 2);
        assert_eq!(event.merged_mass, 2);
        assert_eq!(field.wells().iter().map(Well::mass).sum::<u64>(), 3);
        assert!(field.wells().iter().any(|well| well.provenance().len() == 2));
    }

    #[test]
    fn identical_keys_make_mass_corrected_attention_exact_for_the_group() {
        let mut field = SemanticField::new(1, 1, 1, MergeWeights::default()).unwrap();
        field.ingest(observation(1, 0, 2.0, 2.0)).unwrap();
        field.ingest(observation(2, 1, 2.0, 4.0)).unwrap();
        let output = field.attend(&[0.5]).unwrap();
        assert!((output[0] - 3.0).abs() < 1e-6);
        assert_eq!(field.wells()[0].mass(), 2);
        assert_eq!(field.wells()[0].key_variance(), 0.0);
    }

    #[test]
    fn rejects_non_finite_vectors_and_bad_dimensions() {
        let mut field = SemanticField::new(2, 1, 1, MergeWeights::default()).unwrap();
        let mut bad = observation(1, 0, f32::NAN, 1.0);
        assert!(field.ingest(bad.clone()).is_err());
        bad.key = vec![1.0, 2.0];
        assert!(field.ingest(bad).is_err());
        assert!(field.is_empty());
    }
}
