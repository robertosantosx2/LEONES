# Read-only Android audit and metrics helpers

Inventory on the MSI/Linux host:

    bash scripts/mobile-home-servers/adb-readonly-audit.sh

Bounded time-series sampling (default: 60 seconds for one hour):

    DURATION_SECONDS=28800 INTERVAL_SECONDS=60 bash scripts/mobile-home-servers/adb-sample-metrics.sh ./a30s-8h.csv

Use ADB_SERIAL to select one authorized device without writing its serial into the report. The scripts omit IMEI, serial numbers, phone numbers, IP/MAC addresses and SSIDs.

Both helpers are read-only on the handset. The sampler records host UTC timestamps, Android uptime, MemAvailable, battery level/temperature/voltage and a bounded thermal-service summary. Battery temperature is in tenths of a degree Celsius when exposed by Android; it is not calibrated power measurement.

Neither script installs packages, pushes files, changes settings, starts services, reboots, invokes root/fastboot, or alters partitions. Reports are written on the host with restrictive permissions. Review all output before publishing; vendor dumps may still contain implementation-specific details.

An inventory or sampled sensor stream is not proof of service availability, persistence, thermal suitability or 24/7 operation.
