# Changelog

## 1.7.1 — first public release

Successfully enabled Developer Mode on the tested Jetta/TechniSat combination, with positive acknowledgements for F198, F199 and 243F, followed by `243F=01` read-back and owner-confirmed engineering-menu access.

- Uses a separate ARM32 native helper with normal main-executable I/O interposition and Android-authorized USB access.
- Uses the existing, hash-checked Autel libraries; no vendor library redistribution or disk patching.
- Handles valid messages returned with a read timeout and requests one received message at a time.
- Matches the tested flow-control filter's three message flags and sizes.
- Follows the factory handler's ordered tester/date preparation before enabling the flag.
- Treats only exact metadata-read NRC 31 refusals as unavailable history; continuing requires a separate confirmation.
- Requires verified private and persistent backups before any write, records unknown history honestly, and never automatically retries a write.

Earlier exploratory versions are not public releases. Personal working files and earlier device reports are not part of this repository. The clock issue remains separate and unresolved.
