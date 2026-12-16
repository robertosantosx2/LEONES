# Strata native ColdStore current-main validation

The current-main source-boundary port is maintained in the Strata fork branch:
research/coldstore-native-offset-safety-20261216

The LEONES workflow .github/workflows/strata-coldstore-port-check.yml checks out that branch and:
1. Configures engine/CMakePresets.json preset cpu-check.
2. Builds the full CPU-check target set (the preset does not expose a target named strata).
3. Runs ink_cold_store_native_file_test and strata_native_artifact_coldstore_test.

The first workflow iteration attempted to build a non-existent cpu-check target named strata and failed before compiling code. The workflow now builds the preset's default target set. That initial failure is a CI-script error, not a source regression; the corrected run is the acceptance evidence.

No CUDA, GGUF runtime, model-quality or performance claim is made by this CPU check.
