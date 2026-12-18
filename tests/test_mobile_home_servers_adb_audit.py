from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]

def test_mobile_home_servers_scripts_have_valid_bash_syntax():
    for script in (ROOT / "scripts/mobile-home-servers").glob("*.sh"):
        result = subprocess.run(["bash", "-n", str(script)], capture_output=True, text=True)
        assert result.returncode == 0, f"{script}: {result.stderr}"

def test_mobile_home_servers_scripts_do_not_contain_mutating_adb_commands():
    for script in (ROOT / "scripts/mobile-home-servers").glob("*.sh"):
        source = script.read_text()
        for token in ["adb push", "adb install", "adb uninstall", "adb reboot", "fastboot ", "settings put", "setprop ", "pm install", "pm uninstall"]:
            assert token not in source, f"{script}: unexpected mutating command {token}"

def test_inventory_helper_omits_unique_device_identifiers():
    source = (ROOT / "scripts/mobile-home-servers/adb-readonly-audit.sh").read_text()
    for token in ["ro.serialno", "ro.boot.serialno", "get-serialno", "imei", "phone_number", "ip route", "ip addr", "wlan0", "wifi_ssid", "mac_address"]:
        assert token not in source, f"potentially identifying field: {token}"
