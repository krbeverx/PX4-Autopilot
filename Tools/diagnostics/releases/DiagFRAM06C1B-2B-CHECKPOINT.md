# DiagFRAM06C1B-2B — Development Checkpoint

## 1. Qualification status

- Status: Hardware-tested development checkpoint
- Platform: 3DR Pixhawk 1 / PX4 FMUv2
- Firmware base: PX4 v1.15.4
- Operating system: NuttX 12.12.0
- Build target: px4_fmu-v2_framdiag
- Branch: diagnostic/fram-restore-authorization
- Base commit: 7fc02e3b718eefa0ec55628dae9e8c9b2f8b4c34
- NuttX commit: 1828e4173e0a0d8a93046e0c4147464b8310b7f3
- Physical FRAM writes enabled: No
- Final release qualification: Pending

## 2. Implementation

Stage B extends the command-driven session expiration implemented in Stage A with an autonomous restore-session watchdog.

Implemented features:

- Native NuttX LPWORK watchdog.
- Nominal watchdog interval of 250 ms.
- Watchdog stale threshold of 2,000 ms.
- Session inactivity timeout of 30 seconds.
- Maximum session lifetime of 300 seconds.
- Nonblocking watchdog mutex acquisition.
- Monotonic session timing.
- Watchdog heartbeat and successful-check monitoring.
- Latched mutex, scheduling and timing fault indicators.
- Session invalidation on detected protection failures.
- Duplicate watchdog startup protection.
- LPWORK stack high-water monitoring.
- Background task session ownership protection.
- SRAM-only restore staging.

No physical FRAM restoration or destructive write-test functionality is enabled.

## 3. Hardware configuration

- Original 3DR Pixhawk 1.
- STM32F42x revision Y.
- FMUv2 constrained-flash configuration.
- SD card removed during qualification.
- Actuators disconnected.
- Raw FRAM isolation active.
- FTL and BCH registration bypassed.
- Registered MTD partitions: 0.
- FRAM capacity: 16,384 bytes.
- FRAM block size: 32 bytes.
- FRAM block count: 512.

## 4. Build resource utilization

| Resource | Utilization |
|---|---:|
| Flash | 349,456 bytes |
| Flash utilization | 33.86% |
| SRAM | 37,224 bytes |
| SRAM utilization | 18.93% |
| ELF text | 346,640 bytes |
| ELF data | 2,816 bytes |
| ELF BSS | 34,408 bytes |

## 5. Hardware qualification results

| Test | Result |
|---|---|
| Autonomous watchdog startup | PASS |
| Autonomous inactivity expiration | PASS |
| Authorized activity refresh | PASS |
| Unauthorized activity does not refresh timeout | PASS |
| Status polling does not refresh timeout | PASS |
| Maximum session lifetime enforcement | PASS |
| Validated-session expiration | PASS |
| Duplicate watchdog startup protection | PASS |
| Sequential session ownership | PASS |
| Background task execution | PASS |
| Competing background session creation | PASS |
| Unauthorized background block rejection | PASS |
| Authorized background block acceptance | PASS |
| Authorized session abort | PASS |
| Final session state consistency | PASS |
| LPWORK stack monitoring | PASS |
| FRAM read verification | PASS |
| FRAM access isolation | PASS |
| Deterministic mutex contention | PENDING |
| Scheduling fault injection | PENDING |
| Stale heartbeat fault injection | PENDING |
| Final Stage B cold restart | PENDING |
| Final Stage B binary backup comparison | PENDING |

## 6. Automated timing qualification

Timing utility: Tools/diagnostics/fram_timing_v2.py

| Test | Observed duration |
|---|---:|
| A5 — Authorized activity refresh | 49.02 seconds |
| A6 — Unauthorized activity | 34.02 seconds |
| A7 — Status polling | 34.02 seconds |
| A8 — Maximum session lifetime | 304.02 seconds |
| A9 — Validated-session expiration | 36.06 seconds |
| Complete regression | 457.14 seconds |

All automated timing and final CRC/counter checks passed.

Cold restart was not exercised by this automated regression.

## 7. Final watchdog observations

| Parameter | Value |
|---|---:|
| Watchdog running | 1 |
| Watchdog healthy | 1 |
| Watchdog callbacks | 10,594 |
| Successful watchdog checks | 10,594 |
| Watchdog expirations | 7 |
| Command expirations | 0 |
| Watchdog lock misses | 0 |
| Mutex errors | 0 |
| Scheduling errors | 0 |
| Timing faults | 0 |
| Health invalidations | 0 |
| Infrastructure invalidations | 0 |
| Final session state | IDLE |
| Session active | 0 |
| Blocks received | 0 |
| Write enabled | 0 |

Nominal accumulated watchdog interval: 44.14 minutes. This is calculated from the callback count and nominal interval, not an independent wall-clock measurement.

## 8. LPWORK stack assessment

| Parameter | Value |
|---|---:|
| Configured LPWORK stack | 1,632 bytes |
| Adjusted stack capacity | 1,576 bytes |
| Observed peak stack usage | 332 bytes |
| Remaining stack | 1,244 bytes |
| Calculated peak utilization | 21.07% |
| Reported rounded-up utilization | 22% |
| Stack samples | 2,649 |
| Stack measurement errors | 0 |

Provisional stack acceptance threshold: 75% utilization.

Retain the existing LPWORK stack configuration.

Stack measurements qualify only the observed execution paths. Fault-injection execution paths remain unqualified.

## 9. FRAM integrity and access isolation

| Counter | Final value |
|---|---:|
| Block read calls | 3,456 |
| Blocks read | 6,144 |
| Byte read calls | 3,456 |
| Bytes read | 196,608 |
| Block write calls | 0 |
| Blocks written | 0 |
| Single-block write calls | 0 |
| Multi-block write calls | 0 |
| Logical erase calls | 0 |
| Blocks erased | 0 |

FRAM counters remained unchanged throughout the B8.2–B8.4 background task qualification sequence.

Most recent verified FRAM CRC32: 1f40fa9e.

Original reference image SHA256:

40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a

A final Stage B binary backup comparison remains pending.

## 10. Preserved artifacts

### Hardware-tested firmware

Filename: DiagFRAM06C1B-2B-StackDiag-FMUv2.px4

SHA256:

19a5346b351c31a7a9c190464c05aef488d697d141136e20086a6af0e75e126d

The build-directory and archived firmware hashes match.

### Timing qualification utility

Filename: fram_timing_v2.py

SHA256:

c448e4231855ab238f0a82581d7227a7b3fd44848dd5089343e8171748644499

Repository and archived copies match. Python syntax validation passed.

### Source recovery patch

Filename: DiagFRAM06C1B-2B-StackDiag.patch

Base commit: 7fc02e3b718eefa0ec55628dae9e8c9b2f8b4c34

SHA256:

a6dd324fb83f484f4d2b6f7a633bc527491c23d24974caa624f485ac5d2e01d4

Source changes: 932 insertions and 32 deletions across two tracked files.

Raw FRAM images and private qualification logs are excluded from the public repository.

## 11. Known limitations

- Background task execution does not establish actual simultaneous mutex contention.
- Deterministic mutex contention and recovery remain unqualified.
- Scheduling failure and stale heartbeat fault-injection tests remain outstanding.
- Permanent mutex or scheduler failure may prevent immediate SRAM invalidation.
- NuttX work queue scheduling does not propagate every underlying watchdog timer startup failure.
- Session tokens provide transaction ownership, not authentication or permanent replay protection.
- The exact autonomous expiration latency has not been independently measured.
- Independent physical verification of SRAM clearing has not been performed.
- The hardware-tested firmware was built with uncommitted Stage B changes.
- Embedded firmware Git metadata identifies the preceding Stage A checkpoint.
- The incremental build retained an earlier build timestamp.
- A clean independent rebuild has not yet been performed.
- Firmware archive hash equality does not establish MCU flash readback equality.
- Normal flight firmware regression and flight qualification remain outside this checkpoint.
- The recurring NSH sysinit fopen error remains unresolved.

## 12. Next qualification phase

- B8.5: Deterministic mutex contention and recovery.
- B8.6: Scheduling failure handling.
- B8.7: Stale heartbeat and timing fault handling.
- B8.8: Final fault assessment.
- B9: Cold restart and final FRAM backup comparison.
- Stage B final release checkpoint.

Fault injection shall be implemented in a separate diagnostic build configuration.

Physical FRAM writes shall remain disabled throughout Stage B qualification.

This checkpoint is not a final release and shall not receive a release version tag.
