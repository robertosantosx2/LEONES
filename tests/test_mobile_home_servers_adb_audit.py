from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "scripts/mobile-home-servers/adb-readonly-audit.sh"

def test_mobile_home_servers_adb_audit_has_valid_bash_syntax():
    result = subprocess.run(["bash", "-n", str(SCRIPT)], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr

def test_mobile_home_servers_adb_audit_is_read_only():
    source = SCRIPT.read_text()
    forbidden = ["adb push", "adb install", "adb uninstall", "adb reboot", "fastboot ", "settings put", "setprop ", "pm install", "pm uninstall", "rm -rf", "mkfs.", "dd if="]
    for token in forbidden:
        assert token not in source, f"unexpected mutating command: {token}"

def test_mobile_home_servers_adb_audit_avoids_unique_identifiers():
    source = SCRIPT.read_text()
    forbidden = ["ro.serialno", "ro.boot.serialno", "get-serialno", "imei", "phone_number", "ip route", "ip addr", "wlan0", "wifi_ssid", "mac_address"]
    for token in forbidden:
        assert token not in source, f"potentially identifying field: {token}"
