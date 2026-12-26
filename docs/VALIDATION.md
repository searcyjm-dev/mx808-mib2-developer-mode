# Validation and limits

The public Windows build passed the five host regression suites (date, filter, UDS, workflow and USB transfer). Extracted from the resulting unsigned APK, the manifest, resources, DEX and all three native libraries matched the tested signed 1.7.1 APK byte for byte. Signing material is separate and remains private. Linux CI is configured to run the same five host suites without scanner hardware or vendor libraries.

## Observed on the vehicle

One original MX808/DT30 and one 2017 Jetta radio were tested. Other Autel models may work, but no other scanner model has been tested. The radio returned software part 5C0035684B and software 0368; hardware H31 and train MST2_US_VW_PQ_P0368T were reported by the owner.

The successful action returned:

```text
Development session: 50 4F 00 32 01 F4
Tester preparation:  6E F1 98
Date preparation:    6E F1 99
Developer Mode write:6E 24 3F
Developer Mode read: 62 24 3F 01
Default session:    50 01 00 32 01 F4
USB errors:         0
```

The owner independently confirmed that the engineering menu became available. Both prior metadata reads were refused with NRC 31. Their unknown values were recorded as null after explicit acceptance. The original flag was captured as 0 before the writes. The private-source export, pre-write persistent copy and computer copy of that before-change record had matching hashes.

An earlier direct flag write without preparation received NRC 24. The ordered preparation plus flag write succeeded; this does not isolate whether each preparation step is independently necessary or prove compatibility with other units.

No vehicle firmware was flashed. The confirmed outcome was Developer Mode enabled with engineering-menu access.

## Automated and mocked checks

- Calendar/BCD validation, including invalid dates and leap dates.
- Exact fixed request allowlist, response identifiers and lengths, malformed and negative replies.
- Matching filter flags/sizes and correct request/response identifier ordering.
- Identity mismatch, already-enabled state, backup failure and exact preparation ordering.
- No writes without explicit limited-history acceptance; only exact metadata-read NRC 31 is eligible.
- Read timeout with valid data, initial receive indications, empty reads, invalid returned counts, access-denied stops and rejected preparation writes.
- Single write attempts, failed read-back and default-session cleanup failure.
- USB chunk boundaries and final zero-length-packet behavior.
- Native before-change file tests: matching private/persistent records, exclusive creation, failed mirror, invalid date and honest null metadata.
- Adapter integration using an ordinary pipe instead of USB: both allowed backup paths work, unrelated file writes are rejected and USB transfer counts stay zero.

The device-native tests were run on the MX808 without Autel or ECU calls from their test entry points. The installed app's offline check also reported zero device opens and zero USB transfers. APK signatures and transfer read-back hashes were checked.

CI runs the portable host protocol/workflow tests. It does not connect to a vehicle or prove Android/vendor-library compatibility. Actual scanner initialization has not been fully audited. A passing build or host test is not evidence that another radio can safely use this release.
