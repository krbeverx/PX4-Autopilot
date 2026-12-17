# DiagFRAM06C1B-2B — Autonomous Watchdog Release Report

## 1. Release identification

| Property | Value |
|---|---|
| Proposed release tag | v1.15.4-1.0.7 |
| Release date | 2026-12-17 |
| PX4 base version | 1.15.4 |
| Hardware | 3DR Pixhawk 1 / FMUv2 |
| MCU | STM32F42x Rev Y |
| Development branch | diagnostic/fram-restore-authorization |
| Qualified PX4 commit | ba59d91d1dd684c7498ba9a76ac533e21a46655e |
| NuttX commit | 1828e4173e0a0d8a93046e0c4147464b8310b7f3 |
| NuttX version | 12.12.0 |
| Qualification scope | Non-destructive bench diagnostics |
| Physical FRAM writes | Disabled |

## 2. Executive summary

Stage B implements and qualifies an autonomous restoration-session watchdog using the NuttX LPWORK queue.

The watchdog independently enforces restoration-session inactivity and maximum-lifetime limits. It detects infrastructure failures, invalidates affected sessions, and maintains latched fault indications until restart.

All planned Stage B functional acceptance tests have been completed. The final hardware integrity verification and independent dual FRAM backup passed.

The original FRAM contents remain unchanged.

This release does not authorize physical FRAM restoration, raw write qualification, or flight operations.

## 3. Implemented capabilities

- Autonomous watchdog execution at a nominal 250 ms interval.
- Session inactivity timeout of 30 seconds.
- Absolute session lifetime of 300 seconds.
- Watchdog stale threshold of 2 seconds.
- Nonblocking watchdog mutex acquisition.
- Latched mutex, scheduling, and timing faults.
- Autonomous session invalidation.
- Foreground watchdog health enforcement.
- Deferred cleanup when the restoration mutex is unavailable.
- Watchdog execution and expiration counters.
- LPWORK stack high-water instrumentation.
- Separate fault-injection firmware target.
- Compile-time exclusion of fault-injection functionality from the normal diagnostic target.
- Continued SRAM-only restoration staging.

## 4. Firmware build results

| Build target | Flash bytes | Flash utilization | Static SRAM bytes |
|---|---:|---:|---:|
| px4_fmu-v2_default | 994984 | 96.40% | 22764 |
| px4_fmu-v2_framdiag | 349840 | 33.89% | 37224 |
| px4_fmu-v2_framfault | 354264 | 34.32% | 37288 |

All three targets built successfully.

Compile definitions and ELF symbol inspection confirmed the intended separation of normal firmware, FRAM diagnostics, and fault-injection functionality.

The initial default build reported a clock-skew warning. Host and WSL time were subsequently checked, no future-dated source files were identified, and the default target was rebuilt with unchanged resource utilization. Absence of the warning during the subsequent build was not independently recorded.

## 5. Acceptance firmware archives

Archive directory: C:\PX4-Firmware

### Default firmware

File: DiagFRAM06C1B-2B-Acceptance-ba59d91d1d-default.px4

SHA256:

cbae096140be67c5394ae3a68db9826f0a855fb4fea9afd8fd8cf62ed2c6226d

### FRAM diagnostic firmware

File: DiagFRAM06C1B-2B-Acceptance-ba59d91d1d-framdiag.px4

SHA256:

edc67fbf89a9f427086c502e6afc51ac836ca942f1866a84e60724236d228ef7

### Fault-injection firmware

File: DiagFRAM06C1B-2B-Acceptance-ba59d91d1d-framfault.px4

SHA256:

4075b9d8f28973152bbad11c047d852d4c5b3858de93bec6f8a5f6283b581361

All three archived firmware packages were compared against their respective build outputs using cmp. All comparisons passed.

These checksums identify packaged PX4 firmware files.

## 6. Hardware qualification

### 6.1 Watchdog and fault-injection qualification

| Qualification activity | Result |
|---|---|
| Autonomous session expiration | PASS |
| Session ownership enforcement | PASS |
| Duplicate watchdog startup handling | PASS |
| Background command interaction | PASS |
| Short-duration mutex contention | PASS |
| Excessive mutex contention | PASS |
| Simulated scheduling failure | PASS |
| Deferred terminal cleanup | PASS |
| Callback heartbeat fault injection | PASS |
| Foreground heartbeat fault injection | PASS |
| Fault persistence until restart | PASS |
| Cold-restart recovery during development | PASS |
| Stack utilization | PASS |

Detailed fault-injection results and limitations are retained in the supporting Stage B qualification reports.

### 6.2 Final timing acceptance

| Test | Utility | Duration | Result |
|---|---|---:|---|
| T0 — Baseline verification | V3/V4 | N/A | PASS |
| A5 — Authorized activity refresh | V3 | 49.02 s | PASS |
| A6 — Unauthorized activity | V3 | 34.02 s | PASS |
| A7 — Status query activity | V3 | 34.02 s | PASS |
| A8 — Maximum session lifetime | V4 | 304.02 s | PASS |
| A9 — Validated session expiration | V4 | 36.08 s | PASS |
| Final CRC and driver counters | V4 | N/A | PASS |

The V3 acceptance run encountered an unexpected maximum-lifetime expiration before its final scheduled block transfer.

Host and firmware timing measurements agreed within approximately 3–5 milliseconds through 280 seconds. No watchdog infrastructure fault was recorded.

The precise cause of the original timing anomaly remains unresolved.

V4 added post-sleep timing instrumentation and revised the final A8 activity schedule. The last authorized block was transferred at 280 seconds, the session remained active at 290 seconds, and autonomous maximum-lifetime expiration was confirmed at 304 seconds.

The V4 targeted regression passed without firmware modifications or relaxation of the configured timeout requirements.

The combined V3 and V4 results constitute the final timing acceptance evidence.

### 6.3 Final watchdog measurements

| Parameter | Observed value |
|---|---:|
| Restore state | IDLE |
| Session active | 0 |
| Watchdog healthy | 1 |
| Watchdog callbacks | 18486 |
| Watchdog checks | 18486 |
| Watchdog lock misses | 0 |
| Mutex errors | 0 |
| Scheduling errors | 0 |
| Timing faults | 0 |
| Autonomous expirations | 6 |
| Command-driven expirations | 0 |
| Health invalidations | 0 |
| Infrastructure invalidations | 0 |
| Write enabled | 0 |

### 6.4 Stack utilization

| Parameter | Value |
|---|---:|
| Configured LPWORK stack | 1632 bytes |
| Adjusted stack capacity | 1576 bytes |
| Peak observed utilization | 332 bytes |
| Remaining stack | 1244 bytes |
| Calculated peak utilization | 21.07% |
| Reported rounded peak utilization | 22% |
| Acceptance threshold | 75% |
| Margin below threshold | 850 bytes |
| Stack samples | 4622 |
| Stack sampling errors | 0 |

Stack utilization is acceptable for the exercised Stage B execution paths. These measurements do not establish an exhaustive worst-case stack requirement.

## 7. Final FRAM integrity

| Parameter | Result |
|---|---|
| Device ID | 0x00020000 |
| Capacity | 16384 bytes |
| Block size | 32 bytes |
| Block count | 512 |
| Single-block reads | 512/512 |
| Multi-block reads | 64 |
| Data mismatches | 0 |
| Single-block CRC32 | 0x1f40fa9e |
| Multi-block CRC32 | 0x1f40fa9e |
| Zero bytes | 15445 |
| 0xFF bytes | 0 |
| Verification result | PASS |

### Driver statistics before final backup

| Counter | Value |
|---|---:|
| Block read calls | 2880 |
| Blocks read | 5120 |
| Byte read calls | 2880 |
| Bytes read | 163840 |
| Block write calls | 0 |
| Blocks written | 0 |
| Single-block write calls | 0 |
| Multi-block write calls | 0 |
| Maximum write block count | 0 |
| Logical erase calls | 0 |
| Blocks erased | 0 |

No FRAM write or erase requests were recorded during the final acceptance session through this measurement.

## 8. Final dual FRAM backup

Two independent FRAM captures were completed successfully.

Both captures contain 16384 bytes and are byte-for-byte identical.

NuttX CRC32: 1f40fa9e

SHA256:

40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a

The SHA256 matches the original reference established during DiagFRAM06B.

Final backup location:

C:\PX4-Firmware\FRAM06C1B-2B-Acceptance-Final\20261217T214850_060448Z

FRAM binary images and raw capture logs remain private and are not included in the public source repository.

## 9. Acceptance test utilities

### V3

Repository path: Tools/diagnostics/fram_timing_v3.py

SHA256:

adcfc11e1300943fec333e49b3577c35124f113e87570bdcd7dd8ff8206d5096

Qualification log:

FRAM-timing-v2\20261217T203508_210616Z

### V4

Repository path: Tools/diagnostics/fram_timing_v4.py

SHA256:

6cd267b0e715ba4701c5e7a496c35d076af1b9a422d60f8b53aedec07bff64b6

Qualification log:

FRAM-timing-v4\20261217T214003_629222Z

Both utilities were preserved byte-for-byte from their tested Windows copies.

The outdated V2 identification in the utility docstrings is intentionally retained to preserve exact qualification artifact checksums.

## 10. Release traceability

The proposed release tag shall point directly to the qualified PX4 source commit:

ba59d91d1dd684c7498ba9a76ac533e21a46655e

The acceptance firmware was built before creation of the proposed release tag and reports vendor version 1.0.6.

The independent tagged build is expected to report vendor version 1.0.7.

The hardware-tested acceptance firmware and the independently rebuilt tagged firmware are distinct binary artifacts.

The independent tagged build shall not be represented as hardware-tested or byte-identical to the acceptance firmware.

This release report and the preserved acceptance utilities shall be committed separately on the development branch.

Independent recursive checkout and build verification remain pending at the time of this report.

## 11. Known limitations

- The original V3 A8 timing anomaly remains unexplained.
- Simulated scheduling failures do not establish coverage of every internal NuttX scheduling failure.
- Deferred cleanup may temporarily retain an active session indication until health enforcement executes.
- Console output under the restoration mutex can contribute to timing delays.
- Stack measurements cover exercised execution paths only.
- The asynchronous watchdog fault-latch and state-transition race requires further consideration before Stage C authorization.
- Session tokens provide transaction ownership, not cryptographic authentication.
- CRC verification provides integrity checking, not authentication.
- Physical FRAM write behavior has not been qualified.
- The final acceptance regression did not repeat cold-restart testing.
- Flight qualification has not been performed.

The consolidated Stage B engineering assessment remains the controlling reference for detailed observations and engineering limitations.

## 12. Stage C entry requirements

The next development milestone shall introduce guarded authorization using an ARMED restoration state.

Planned Stage C requirements include:

- Explicit authorization of a validated session.
- A nominal 10-second authorization lifetime.
- Single-use simulated authorization consumption.
- Watchdog health enforcement during authorization.
- Resolution of asynchronous fault-latch and state-transition concerns.
- Authorization invalidation following expiration or infrastructure failure.
- Continued prohibition of physical FRAM writes.

Physical restoration shall remain a separate, explicitly authorized development milestone.

## 13. Qualification disposition

Stage B functional and hardware acceptance: PASS.

Final FRAM integrity verification: PASS.

Final dual FRAM backup: PASS.

Original FRAM contents preserved: PASS.

Release publication and independent tagged build verification: PENDING.

Stage B is accepted within its defined non-destructive diagnostic scope.

No additional functional testing is planned for this milestone.
