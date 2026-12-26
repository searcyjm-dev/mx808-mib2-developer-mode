# Contributing

Keep changes limited and explain the exact tested hardware/software combination. A successful test on one radio is not proof of another target's support. Do not remove identity, library, backup, acknowledgement or single-attempt checks to make a test pass.

Run the host tests and the Android source build where available. Changes to requests, write ordering or unavailable-history handling need meaningful negative-path tests. CI has no vehicle and cannot validate new compatibility claims.

Do not submit proprietary libraries, firmware, decompiled vendor source, raw private backups, credentials or personal diagnostic reports. Summaries of observed behavior and redacted protocol replies are enough for discussion.

New mutations must be explicit in the UI and documented with their backup/restore limitations. This project does not implement arbitrary commands, firmware flashing or security-key routines.
