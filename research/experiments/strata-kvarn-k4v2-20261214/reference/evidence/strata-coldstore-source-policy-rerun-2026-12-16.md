# ColdStore source-policy test rerun request — 2026-12-16

The Strata fork branch research/coldstore-native-offset-safety-20261216 has advanced beyond the previous full-suite PASS commit fefbac659680d51fc74461964f56bfef53f45e01.

New source changes:
- Extracted the native-vs-adapter ColdStore policy into ink_cold_store_source_policy.hpp.
- Added deterministic cases for native SSD-only, adapter SSD-only, adapter with RAM preload, native resident-only and native bounded-ring policy.
- Registered ink_cold_store_source_policy_test in the CPU CTest preset.

New Strata branch head: ce73829768c7e1bee60827e919b87687b1f75f0d (plus preceding policy/CMake commits).

The previous 529-target / 224-test full CPU suite remains valid for the earlier source-boundary implementation only. This note intentionally claims no validation of the new helper/test. The hosted ColdStore workflow should rebuild the updated branch and rerun the full CPU CTest preset before this revision is marked passed.
