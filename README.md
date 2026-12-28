# ESP32 Smart Water Tank Automation

A two-float filling controller for a classic ESP32 DevKit. Local control runs independently of Wi-Fi. An optional read-only dashboard and MQTT over TLS expose the requested pump state. Rebuilt prototype • bench validation pending.

**First run** — Leave the relay and pump disconnected. The default build simulates pump commands, drives the two indicators and prints JSON over USB. No network credentials are required.

![Low voltage wiring](wiring.svg)

## Hardware

Use a USB-powered ESP32 DevKit, two dry-contact float switches, a maintained toggle, two LEDs with separate 1 kΩ resistors, breadboard and leads. For later bench work use a 3.3 V logic-compatible active-low relay interface with a hardware default-off bias during reset. Verify the interface independently. Never drive a relay coil directly from GPIO or feed 5 V into an input.

| GPIO | Connection | Active condition |
|---|---|---|
| 27 | Upper float to GND | Raw LOW means full with INVERT_TOP=true |
| 25 | Lower float to GND | LOW means water present |
| 13 | Toggle to GND | Closing requests ON, opening requests OFF |
| 26 | 1 kΩ then lower LED anode, cathode to GND | HIGH when wet |
| 33 | 1 kΩ then upper LED anode, cathode to GND | HIGH when full |
| 22 | Optional relay input | LOW only when enabled and commanded |

Only the low-voltage signal side is shown. The upper input is inverted in software so logical HIGH means full. If your upper contact opens at full, set INVERT_TOP=false and repeat all tests. The default wiring cannot detect a broken upper wire, which can look like an unfilled tank. Provide independent overflow, dry-run, overload and emergency isolation protections. A qualified electrician should design and install pump power circuitry. This prototype has no flow feedback or certified protective functions.

## Build and run

1. In Arduino IDE install **esp32 by Espressif Systems** (target 3.1.3) and **PubSubClient by Nick O'Leary** (2.8). Select **ESP32 Dev Module** and the USB port.
2. Open [TankController.ino](TankController/TankController.ino) in its existing folder. Verify and upload. Open Serial Monitor at 115200 baud with newline enabled.
3. Follow [bench tests](TESTING.md). Status prints once per second. With enabled=0, motor=1 means simulated demand only.
4. Only after independent checks, set DRIVE_RELAY=true in Settings.h for an unloaded relay test. Verify the relay stays off through power-up, reset and firmware upload. GPIO may float before setup. The software flag cannot protect against startup transients.

## Control rules

After 500 ms of startup settling the controller enters AUTO unless a stored timeout blocks it. The initial toggle position is ignored. An empty tank can request immediate filling on boot, even after a power interruption. At partial level AUTO continues an existing fill but does not start a new one. Full stops immediately, clears overrides and inhibits starting until the upper input clears for 80 ms. A full indication with a dry lower sensor shows CHECK FLOATS and inhibits filling.

The latest switch edge or accepted cloud command wins until full or AUTO. A simultaneous switch edge wins over a queued cloud command. An OFF override persists even when empty. A cloud override survives network loss until another input, full, timeout or reboot. The toggle is not an emergency disconnect. ON commands cannot restart the timer during a continuous fill.

| USB command | Effect |
|---|---|
| auto | Return to automatic control |
| limit 600 | While stopped, save 10–3600 seconds in Preferences. Default 600. |
| reset | After investigating a timeout, clear the stored trip while stopped. Send auto separately to resume an empty tank. |

Only the limit and timeout latch persist. Rebooting during a fill resets elapsed time. A timeout bounds a single uninterrupted run and cannot detect repeated short cycles or a welded relay.

## Optional networking

Copy Secrets.example.txt to TankController/Secrets.h **locally**. Set SSID and WIFI_PASS. Leave HOST empty for dashboard only. Use the IP printed over USB to open http://DEVICE-IP/ or /status on a trusted private LAN. HTTP is unauthenticated and read-only. Do not expose it to the internet. The network task retries Wi-Fi and broker connections. During TLS retries the dashboard may pause.

For MQTT, set HOST to the broker DNS name, fill USER and PASS, and paste its trusted root CA PEM between the raw string delimiters. Port 8883, server certificate validation and network time are required. Use a private broker and restrict publish/subscribe rights per device. Change both topics in Settings.h before running multiple units. Never commit credentials, client keys or a populated Secrets.h. Browser uploads may ignore .gitignore.

Status on esp32/pub every five seconds includes a rotating token. Example:

    {"level":"PARTIAL","motor":0,"enabled":0,"source":"AUTO","trip":0,"limit_s":600,"token":12345}

Publish one non-retained compact message to esp32/sub using the latest token. Keep the exact key order, digits and spacing shown.

    {"motor":1,"token":12345}

Use 0 for OFF, 1 for ON, 2 for AUTO. A matching token is consumed once and refreshed in the next report. Stale or malformed commands are ignored. The token limits replay and does not replace broker authentication. Confirm results in a subsequent status message. MQTT delivery is best effort.

## Publishing

Create a public repository named ESP32-Smart-Water-Tank-Automation. Upload the extracted contents so README.md is at the root. Include hidden .github and .gitignore when using Git. Review staged files for secrets and confirm the [MIT license](LICENSE) suits you before publishing. Document actual hardware test results and known limitations. Report issues with board model, software versions, switch positions and sanitized logs.
