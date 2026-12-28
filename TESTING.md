# Verification checklist

Run from the repository root on a computer with GCC:

    g++ -std=c++11 -Wall -Wextra -Werror tests/control.cpp -o control
    ./control

This tests Control.h only. The included GitHub Actions workflow also attempts an ESP32 compile when pushed. Check the Actions result before relying on the build.

## Bench sequence

Keep the pump and relay disconnected, DRIVE_RELAY=false. For the default configuration, simulate closed switches by grounding the indicated pins. Leave other inputs open. Wait one second between observations.

| Action | Expected serial result |
|---|---|
| Ground 25 only and reboot | PARTIAL, motor 0 |
| Release 25 | EMPTY, motor 1 |
| Ground 25 | PARTIAL, motor 1 |
| Ground 27 | FULL, motor 0 |
| Toggle 13 while full | Always 0 |
| Release 25 while 27 grounded | CHECK FLOATS, motor 0 |
| Restore 25 then release 27 | PARTIAL, motor 0 |
| Open 13 then close it | SWITCH, motor 1 |
| Open 13 then release 25 | SWITCH, motor 0 despite empty |
| Send limit 10 then auto | Motor 1 followed by trip 1 and motor 0 after 10 s |
| Reboot while tripped | Still stopped and tripped |
| Send reset, then limit 600 | Stopped, trip 0, limit_s 600 |
| Ground 25 and send auto | PARTIAL, motor 0 |

## Network checks

1. Compare /status with USB output. Confirm the page indicates simulation.
2. With the tank partial and switch open send ON with the current token. Confirm CLOUD and motor 1. Reuse the old token for OFF and verify no change.
3. Close and reopen the switch to stop. Confirm a fresh cloud ON can take control again. Ground 27 and confirm every ON request is inhibited.
4. Disconnect Wi-Fi. Repeat the local float tests, then restore Wi-Fi and verify the dashboard and MQTT reconnect. Try an incorrect CA and verify no MQTT session succeeds.
5. Record actual board, core version, polarity and measured results before connecting any equipment. Verify independent cutoffs separately.
