# MX808 MIB2 Developer Mode

An Android app that enabled the engineering menu on a **2017 Volkswagen Jetta** with a **TechniSat/Preh Discover Media 5C0035684B, H31, MST2_US_VW_PQ_P0368T**, using an **Autel MX808 and its DT30 interface**.

The tested release is **1.7.1**. The radio acknowledged the preparation writes and Developer Mode change, returned `243F=01` on read-back, and the vehicle owner confirmed that the engineering menu became available.

**This enables Developer Mode. It does not fix the original infotainment clock synchronization problem.** Compatibility is deliberately narrow: the app checks the radio identity and the exact installed Autel library hashes. Other radios, firmware versions, scanners and Android versions are unverified.

## Tested combination

| Component | Tested value |
| --- | --- |
| Vehicle | 2017 VW Jetta |
| Radio | TechniSat/Preh Discover Media, 5C0035684B, H31 |
| Firmware | MST2_US_VW_PQ_P0368T; identification reports software 0368 |
| Scanner | Original Autel MX808; Android 4.4.4 / API 19 / armeabi-v7a |
| Autel app | 3.96 |
| Interface | DT30; USB A5A5:2539, manufacturer AUTELTechni, product MaxiFlash JLR |
| DT30 firmware | V2.07 |
| Pass-through library | V1.24.01; reported API 04.06.02 |
| Diagnostic route | ISO15765, 500 kbit/s, request 0x773 / response 0x7DD |

## Get the app

Download **MX808-5F-Developer-1.7.1.apk** from the [v1.7.1 release](https://github.com/searcyjm-dev/mx808-mib2-developer-mode/releases/tag/v1.7.1) and compare its SHA-256 with the release checksum file.

Install it on the compatible MX808 using Android's normal APK installation. Allow installation from unknown sources if your scanner requires that setting. The app then requests its own Android USB permission when the DT30 is powered. It needs no root access and makes no network requests.

The app uses existing Autel libraries on the scanner. **Autel libraries, scanner software, VW firmware, signing keys and private vehicle backups are not distributed in this project.** If the checked libraries are absent or differ, the app stops. Do not replace the scanner's libraries with files from another device to make it pass.

## Use

1. Park the vehicle, leave the engine off and switch the ignition on. Close Autel Diagnostics before using this app.
2. Open **MX808 5F Developer 1.7.1**. **Check library bridge** runs an offline control without opening USB or sending vehicle commands.
3. Connect the DT30/OBD cable and grant this app USB permission. **Read DT30 version** opens no vehicle channel.
4. Run **Read 5F and Developer Mode**. It checks the part/software, enters the temporary Development diagnostic session, reads the flag and tries to read the prior tester/date records. Read performs no persistent vehicle-setting write.
5. If the target matches and the flag is off, check the displayed **diagnostic record date**. Use Enable only after reading its confirmation.
6. On the tested unit, the radio refused the prior F198/F199 reads with NRC 31. The app then offers **Enable with unavailable tester/date history**. **Those unreadable old tester/date values cannot be backed up or restored from the backup.** Continuing requires the separate **Accept limitation and enable** confirmation; Cancel makes no write.
7. The app rechecks the radio and flag, creates matching verified private and persistent before-change backups, performs the fixed preparation/change sequence once, and reads back Developer Mode. If any write is refused or the outcome is unconfirmed, stop and keep the report instead of repeating Enable.
8. Only after `ENABLE_OK` and `Read-back confirmed 243F=01`, restart the radio manually with its power knob. Hold MENU to access the Testmode/engineering menu. Button behavior may vary by unit.

After finishing, unplug and reconnect the OBD cable before returning to native Autel Diagnostics. Claiming the USB interface may temporarily detach its kernel driver.

## What Enable writes

The confirmation and source code restrict Enable to these ordered writes:

| Record | Requested value |
| --- | --- |
| F198 tester preparation | Six `FF` bytes, matching the supplied unit's factory handler |
| F199 diagnostic date | The displayed date as packed BCD `YY MM DD` |
| 243F Developer Mode | `01` |

Each write needs a positive matching acknowledgement before the next. The app does not insert extra reads between those writes, does not automatically replay them, and attempts to return to the default diagnostic session afterward.

This changes tester/date metadata as well as Developer Mode. The F199 date is a diagnostic record; it does not set the infotainment clock. No ECU reset, firmware flash, coding, security-key calculation or arbitrary diagnostic command entry is implemented.

## Keep your backups

Before the first write, the app syncs and reads back matching backup files in:

- Its own private app storage.
- `Download/MX808-5F-Backups/local.mx808.inspector.v17-live/` on the tablet.

It also provides **Export saved backups** and saves text reports under `Android/data/local.mx808.inspector.v17/files/`. Export and verify your own files on another computer before uninstalling or replacing an app. Private files are deleted by uninstall; the persistent Download copies are outside app storage.

Backups record the observed flag, readable fields, intended values and any explicit NRC 31 refusals. An unreadable value is `null`, not an invented original. Do not upload backups or unredacted diagnostic reports to public issues.

## Source and verification

- [Build from source](docs/BUILDING.md)
- [Protocol and implementation](docs/PROTOCOL.md)
- [Test results and limits](docs/VALIDATION.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Release notes](CHANGELOG.md)

The code is MIT licensed. This is an independent community project; it is not an Autel or Volkswagen release. See [NOTICE.md](NOTICE.md) for distribution scope.
