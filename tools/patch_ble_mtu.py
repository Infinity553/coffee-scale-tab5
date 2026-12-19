# PlatformIO pre-build script: backports an Arduino-ESP32 BLE client fix.
#
# Some scales (e.g. the BOOKOO Themis Ultra) start the ATT MTU exchange themselves
# as soon as the link is up. BLEClient::connect() in core 3.3.7 then gets
# BLE_HS_EALREADY from its own request, reports a failed connection and leaves the
# link open, so the scale stops advertising and is never found again.
# Fixed upstream in https://github.com/espressif/arduino-esp32/pull/13111
# Remove this script once the platform in platformio.ini includes that fix.
import os
import sys

Import("env")  # noqa: F821  (provided by PlatformIO)

MARK = "mtuAlreadyExchanged"
OLD_CHECK = """        if (rc != 0) {
          log_e("BLEClient", "MTU exchange error; rc=%d %s", rc, BLEUtils::returnCodeToString(rc));
          break;
        }
"""
NEW_CHECK = """        bool mtuAlreadyExchanged = (rc == BLE_HS_EALREADY);  // backport of arduino-esp32 PR 13111
        if (rc != 0 && !mtuAlreadyExchanged) {
          log_e("MTU exchange error; rc=%d %s", rc, BLEUtils::returnCodeToString(rc));
          break;
        }
        rc = 0;
"""
OLD_TAIL = """          BLESecurity::startSecurity(client->m_conn_id);
        }

        // In the case of a multiconnecting device we ignore this device when
"""
NEW_TAIL = """          BLESecurity::startSecurity(client->m_conn_id);
        }

        if (mtuAlreadyExchanged) {
          break;  // release connect() with rc = 0
        }

        // In the case of a multiconnecting device we ignore this device when
"""

framework = env.PioPlatform().get_package_dir("framework-arduinoespressif32")  # noqa: F821
path = os.path.join(framework or "", "libraries", "BLE", "src", "BLEClient.cpp")
if not os.path.isfile(path):
    sys.exit("patch_ble_mtu: %s not found" % path)
with open(path, encoding="utf-8", newline="") as f:
    src = f.read()

if MARK in src:
    print("patch_ble_mtu: BLE client fix already present")
elif src.count(OLD_CHECK) == 1 and src.count(OLD_TAIL) == 1:
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(src.replace(OLD_CHECK, NEW_CHECK).replace(OLD_TAIL, NEW_TAIL))
    print("patch_ble_mtu: applied the BLE client fix")
else:
    sys.exit("patch_ble_mtu: BLEClient.cpp changed, check whether the fix is still needed")
