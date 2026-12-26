# Protocol and implementation

## Fixed workflow

The application verifies part **5C0035684B** and software **0368**. It uses ISO15765 at 500 kbit/s, TX **0x773**, RX **0x7DD**, normal 11-bit addressing. All three flow-control filter structures use ProtocolID 6, DataSize 4 and TxFlags 0x40.

| Purpose | UDS payload |
| --- | --- |
| Software part | `22 F1 87` |
| Software version | `22 F1 89` |
| Development session | `10 4F` |
| Developer Mode read | `22 24 3F` |
| Prior tester record probe | `22 F1 98` |
| Prior date record probe | `22 F1 99` |
| Tester preparation | `2E F1 98 FF FF FF FF FF FF` |
| Date preparation | `2E F1 99 YY MM DD`, with validated packed BCD date |
| Enable | `2E 24 3F 01` |
| Default session cleanup | `10 01` |

The native workflow checks identity again immediately before enabling. Already-enabled units do not receive preparation writes. Before any write it captures the known flag and readable history, writes both backup copies with exclusive creation, syncs them and verifies identical contents.

The three writes are sequential and require positive acknowledgements. A negative reply, malformed reply or timeout stops later writes. A flag write without confirmed read-back is reported as uncertain; it is never automatically replayed. Default-session cleanup and USB release are attempted afterward.

## Unavailable metadata

On the tested unit, `22 F198` and `22 F199` each returned `7F 22 31` in the accepted Development session. This establishes read unavailability in that context, not universal write-only behavior or permission to ignore other errors.

Only these two exact read/NRC combinations receive the special unavailable result. Other DIDs, malformed lengths, timeouts, access denial and all rejected writes remain stops. The normal enable mode still requires complete history. A distinct UI-confirmed action permits the fixed preparation with unavailable prior history and records that explicit acceptance, the refusal codes and `null` fields in the before-change record.

## USB helper

The tested scanner's normal app permissions cannot use the privileged `/dev/j25340` device node directly. A separate executable exports ordinary `open`, `read`, `write`, `close`, `ioctl`, `fcntl`, `select` and `poll` implementations. Normal Android linker resolution directs the existing pass-through library's driver calls to this adapter in its own helper process.

The adapter maps the virtual device to an Android-authorized USB descriptor, using bulk IN 0x81 and OUT 0x02, 64-byte transfers and the observed final zero-length-packet convention. It delegates unrelated descriptors to libc, restricts file writes to the two exact backup paths, and does not patch the scanner driver or vendor library.

A control library exercises all eight callbacks using simulated data before hardware APIs are called. The helper is deadline-bounded and arranged to terminate if its parent worker dies. The Android service releases the interface and connection after the action.

## Code layout

- `app/source/`: Android UI, USB permission/claim, worker service, library hashes and owned-file backup export.
- `native/worker.c`: fixed pass-through calls, bounded query/response processing, reports and verified before-change files.
- `native/workflow.h`: identity checks, backup ordering, explicit limited-history handling and write sequencing.
- `native/uds_fixed.h`, `date_fixed.h`, `filter_fixed.h`: fixed request/response, date and filter constraints.
- `native/helper_adapter.c`: I/O interposition and authorized USB transport.
- `native/launcher.c`: isolated helper execution and bounded output collection.
- `native/*_test.c`: host and device-native mocked tests.

The protocol sequence was derived from supplied firmware behavior and validated by the live diagnostic replies. No firmware excerpts or decompiled vendor source are distributed here. Online session/adaptation context: [MIB guide](https://mibvault.com/wiki/mqb-coding/5f-enabling-developer-mode-and-hidden-menu), [OBDeleven diagnostic service change](https://obdeleven.com/diagnostic-service-change).
