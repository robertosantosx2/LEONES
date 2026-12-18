# Read-only Android audit helper

Run on the MSI/Linux host with one authorized Android device connected:

    bash scripts/mobile-home-servers/adb-readonly-audit.sh

To select a device without including its serial in the report, set ADB_SERIAL in the environment and pass an output directory.

The report contains non-unique model/build properties, memory/storage summaries, Android-reported battery/thermal summaries, Termux package presence and boot count when exposed. It omits serials, IMEI, phone numbers, IP/MAC addresses and SSIDs.

The helper does not install/uninstall packages, push files, change settings, start services, reboot, invoke root/fastboot, or alter partitions. It creates a private report directory on the host (umask 077). Review the output before publishing; vendor dumps may still contain implementation-specific details.

An inventory is not proof of service availability, persistence, thermal suitability or 24/7 operation.
