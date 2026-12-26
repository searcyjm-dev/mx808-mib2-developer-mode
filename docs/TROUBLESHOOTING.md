# Troubleshooting

## Library hash mismatch or unsupported Android

The release is restricted to the tested Android 4.4/API 19 ARM32 scanner and known installed Autel files. Stop if the app reports a mismatch. Do not disable checks or overwrite Autel libraries to force compatibility; report the scanner/app version without uploading proprietary files.

## DT30 absent or USB permission not granted

The DT30 must be powered. Grant permission to this app, not only to Autel Diagnostics. Close native Autel Diagnostics before claiming its interface. After finishing, disconnect/reconnect the OBD cable before returning to the native app.

## Developer Mode read succeeds, tester/date read returns NRC 31

This was observed on the tested radio. Version 1.7.1 records unavailable prior records and offers a separate confirmation. The flag and readable fields remain backed up, but unreadable old tester/date values cannot be restored from that backup. Cancel if you do not accept this limitation. Other read failures do not qualify for this branch.

## NRC 24 on Enable

An initial version omitted the tester/date preparation and received this sequence error. The tested release sends F198 then F199 before 243F, with positive acknowledgements required between writes. If the current release still reports an error, stop, retain the report and do not add random login codes or repeat writes.

## No response or unexpected identity

The tested route does not prove that another vehicle routes 5F the same way. Verify the supported combination and stationary ignition-on setup. The app deliberately does not scan other addresses or bypass identity checks.

## Enable outcome unconfirmed

Read the current state before another write attempt. Preserve the before-change files and complete report. The app attempts cleanup even when a step fails, but a disconnected vehicle cannot provide a final confirmation.

## Reporting an issue

Include the scanner model, Android version, Autel app version, radio part/software and the concise error or final state. Redact VINs, serials, local paths and personal information. Do not post private backups, credentials, proprietary libraries or firmware. The checked library hashes and the public compatibility table are sufficient to describe the supported baseline.
