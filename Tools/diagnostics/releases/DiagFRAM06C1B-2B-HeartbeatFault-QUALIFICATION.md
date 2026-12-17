# DiagFRAM06C1B-2B — Heartbeat Fault Injection Qualification

## 1. Qualification disposition

- Milestone: B8.7
- Qualification date: December 17, 2026
- Hardware: 3DR Pixhawk 1 / FMUv2
- MCU: STM32F42x Revision Y
- Hardware qualification: PASS
- Physical FRAM write authorization: DISABLED
- Release classification: Bench-only diagnostic development checkpoint
- Release tag: Deferred until consolidated Stage B qualification

## 2. Objective

Qualify the watchdog heartbeat staleness detection and fail-closed restoration session invalidation mechanisms through isolated fault injection.

Demonstrate:

- Callback-based heartbeat fault detection.
- Foreground heartbeat fault detection.
- Autonomous invalidation of active restoration sessions.
- Foreground invalidation of active restoration sessions.
- Persistent timing fault latching.
- Rejection of subsequent restoration and fault injection operations.
- Continued watchdog execution following a timing fault.
- Cold restart recovery.
- Preservation of original FRAM contents.

## 3. Source and firmware identity

| Property | Value |
|---|---|
| PX4 base version | v1.15.4 |
| Vendor version | 1.0.6 |
| PX4 branch | diagnostic/fram-restore-fault-injection |
| PX4 commit | 5b360f9befd480dafa41b037ed9d532e0912c6d2 |
| NuttX version | 12.12.0 |
| NuttX commit | 1828e4173e0a0d8a93046e0c4147464b8310b7f3 |
| Build target | px4_fmu-v2_framfault |
| Build variant | framfault |
| Compiler | GCC 13.2.1 |
| Hardware build timestamp | Dec 17 2026 10:21:34 |

Commit description:

`DiagFRAM06C1B-2B: Add isolated watchdog heartbeat staleness injection`

Firmware archive:

`C:\PX4-Firmware\DiagFRAM06C1B-2B-HeartbeatFault-5b360f9bef-FMUv2.px4`

Firmware SHA-256:

`0b89d69df4fad83d3110db94bb47c374a75d962ba02b6e1076c3de5444ae2f04`

The hardware-reported PX4 and NuttX identities matched the qualified source commits.

## 4. Build qualification and isolation

### 4.1 Three-target build verification

| Target | Flash bytes | SRAM bytes | Result |
|---|---:|---:|---|
| px4_fmu-v2_default | 995232 | 22764 | PASS |
| px4_fmu-v2_framdiag | 349848 | 37224 | PASS |
| px4_fmu-v2_framfault | 354272 | 37288 | PASS |

### 4.2 Clean committed fault-target rebuild

| Resource | Usage | Utilization |
|---|---:|---:|
| Flash | 354264 bytes | 34.32% |
| SRAM | 37288 bytes | 18.97% |
| CCSRAM | 0 bytes | 0% |

The clean committed build was archived and used for hardware qualification.

### 4.3 Compile-time isolation

| Target | WRITETEST macro | FAULT_INJECTION macro |
|---|---|---|
| default | Absent | Absent |
| framdiag | Present | Absent |
| framfault | Present | Present |

Compiler command inspection confirmed the expected macro isolation.

ELF string and symbol inspection confirmed that heartbeat injection diagnostic strings and associated state variables were present only in the framfault target.

No NuttX source changes were introduced.

The default-target flash increase of 16 bytes and unchanged reported fault-target SRAM usage despite additional metadata were observed but not independently explained.

## 5. Heartbeat injection architecture

The fault injection implementation is restricted to the isolated framfault build target.

Supported commands:

- `mtd fault heartbeat callback`
- `mtd fault heartbeat foreground`
- `mtd fault status`

The implementation uses one-shot injection requests with mutually exclusive pending fault injection state.

The injection modifies the watchdog heartbeat reference timestamp immediately before the existing timing validation logic.

The injected heartbeat age is 2500 milliseconds.

| Timing parameter | Value |
|---|---:|
| Nominal watchdog interval | 250 ms |
| Watchdog stale threshold | 2000 ms |
| Injected heartbeat age | 2500 ms |
| Session inactivity timeout | 30000 ms |
| Maximum session lifetime | 300000 ms |

The injection does not directly set the timing fault latch or directly invalidate the restoration session.

The existing watchdog timing validation and health enforcement mechanisms perform fault detection and logical session invalidation.

The successful-check timestamp is not modified by heartbeat injection.

No system clock modification or actual scheduler suspension is performed.

## 6. Hardware test configuration

- USB-powered bench configuration.
- MicroSD card removed.
- Actuators disconnected.
- PuTTY serial console on COM6.
- Raw FRAM isolation active.
- FTL and BCH registration bypassed.
- Physical FRAM write functionality disabled.

Verified FRAM geometry:

| Property | Value |
|---|---|
| Device ID | 0x00020000 |
| Block size | 32 bytes |
| Erase size | 32 bytes |
| Block count | 512 |
| Capacity | 16384 bytes |
| BIOC_PARTINFO sector size | 32 bytes |
| BIOC_PARTINFO sector count | 512 |
| Start sector | 0 |

## 7. Primary heartbeat injection qualification

### 7.1 Consolidated test matrix

| Test | Initial state | Injection path | Original age (ms) | Injected age (ms) | Check age (ms) | Health invalidations | Result |
|---|---|---|---:|---:|---:|---:|---|
| F.1 | IDLE | Callback | 251 | 2500 | 250 | 0 | PASS |
| F.2 | IDLE | Foreground | 42 | 2500 | 42 | 0 | PASS |
| G.1 | RECEIVING | Callback | 251 | 2500 | 250 | 1 | PASS |
| G.2 | RECEIVING | Foreground | 247 | 2500 | 247 | 1 | PASS |

All four scenarios demonstrated:

- Exactly one requested heartbeat injection consumed.
- Zero skipped injections.
- No pending injection remaining.
- Timing fault latched.
- Watchdog running but unhealthy.
- No mutex or scheduling fault.
- Final restoration state IDLE.
- Zero ordinary session expirations.
- Zero FRAM write and erase requests.

### 7.2 Autonomous callback invalidation

The G.1 test established an active RECEIVING session containing one synthetic SRAM block.

Following callback heartbeat injection, observational fault status confirmed:

- Restoration state IDLE.
- Zero staged blocks.
- No active restoration session.
- Exactly one health invalidation.
- Timing fault latched.

No foreground health-enforcing command was required to invalidate the session before the observation.

Autonomous logical session invalidation: PASS.

### 7.3 Foreground invalidation

The G.2 test established an active RECEIVING session containing one synthetic SRAM block.

The foreground injection command returned:

```text
FAULT_HEARTBEAT_REQUESTED=FOREGROUND
FAULT_HEARTBEAT_INJECTED=1
FAULT_HEARTBEAT_TIMING_LATCHED=1
FAULT_HEARTBEAT_HEALTH_REASON=Watchdog timing failure
FAULT_HEALTH_INVALIDATION_DELTA=1
WRITE_ENABLED=0
```

Subsequent observational status confirmed the IDLE state, zero staged blocks and no active restoration session.

Foreground logical session invalidation before command return: PASS.

## 8. Persistent timing fault qualification

Watchdog callbacks and successful checks continued following timing fault detection.

G.1 callback-path persistence observations:

- Callback/check count: 435 to 730 to 1086.
- Timing fault remained latched.
- Health invalidation count remained one.
- No additional injections or expirations.

G.2 foreground-path persistence observations:

- Callback/check count: 416 to 682 to 1053.
- Timing fault remained latched.
- Health invalidation count remained one.
- No additional injections or expirations.

Two attempted clean-baseline observations during test sequencing still showed the preceding faulted runtime. These observations were not accepted as cold restart baselines.

Subsequent physical power cycles established clean runtime baselines.

The continued faulted-runtime observations provided additional persistence evidence.

## 9. Faulted command rejection

| Test | Operation | Result |
|---|---|---|
| H.1 | Restore begin | PASS |
| H.2A | Restore block | PASS |
| H.2B | Restore validate | PASS |
| H.3 | Watchdog start | PASS |
| H.4A | Heartbeat callback | PASS |
| H.4B | Heartbeat foreground | PASS |
| H.4C | Schedule once | PASS |
| H.4D | Hold 750 | PASS |

Restoration and fault injection operations were rejected with Watchdog timing failure.

Watchdog restart was rejected with Latched failure.

All eight operations were rejected without creating another restoration session, clearing the fault latch, consuming another injection or increasing the health invalidation count.

FRAM statistics remained unchanged.

## 10. Cold restart and operational recovery

A physical power cycle cleared the timing fault latch and restored normal watchdog health without firmware reinstallation.

Recovery qualification included:

1. Clean IDLE runtime baseline.
2. Successful restoration session begin.
3. Successful staging of one synthetic 32-byte SRAM block.
4. Observation of RECEIVING state.
5. Successful authorized abort.
6. Observation of IDLE state.
7. Unchanged FRAM statistics.

The watchdog remained healthy throughout the recovery sequence.

All injection, expiration and health invalidation counters remained zero.

Operational recovery: PASS.

## 11. LPWORK stack assessment

| Parameter | Value |
|---|---:|
| Configured LPWORK stack | 1632 bytes |
| Adjusted stack capacity | 1576 bytes |
| Primary heartbeat test high-water usage | 284 bytes |
| Final verification and backup high-water usage | 324 bytes |
| Final observed available stack | 1252 bytes |
| Maximum B8.7 observed utilization | 20.56% |
| Reported rounded peak utilization | 21% |
| Final observed stack samples | 251 |
| Stack sampling errors | 0 |

Provisional acceptance threshold: 75% of adjusted stack capacity, or 1182 bytes.

Margin to acceptance threshold: 858 bytes.

The final verification and backup phase produced an additional 40 bytes of observed stack high-water usage.

The exact execution path responsible for this increase was not established.

The B8.7 maximum remains below the previously observed Stage B timing regression maximum of 332 bytes.

No LPWORK stack configuration change is recommended based on the observed test paths.

## 12. Final FRAM integrity qualification

### 12.1 Onboard verification

| Parameter | Result |
|---|---|
| Single-block reads | 512/512 |
| Multi-block reads | 64 |
| Data checked | 16384 bytes |
| Mismatches | 0 |
| Single CRC32 | 0x1f40fa9e |
| Multi CRC32 | 0x1f40fa9e |
| Zero bytes | 15445 |
| FF bytes | 0 |
| Verification | PASS |

### 12.2 Independent dual capture

The Windows fram_backup_v2.py utility captured two independent FRAM images.

Both captures were 16384 bytes and matched each other exactly.

Both captures matched the original reference SHA-256:

`40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a`

NuttX CRC32:

`1f40fa9e`

Final backup directory:

`C:\PX4-Firmware\FRAM06C1B-2B-HeartbeatFault-Final\20261217T175109_949143Z`

Original FRAM content preservation: PASS.

### 12.3 Final cumulative driver statistics

| Counter | Value |
|---|---:|
| Block read calls | 2752 |
| Blocks read | 4096 |
| Byte read calls | 2752 |
| Bytes read | 131072 |
| Block write calls | 0 |
| Blocks written | 0 |
| Single-block write calls | 0 |
| Multi-block write calls | 0 |
| Maximum write blocks | 0 |
| Logical erase calls | 0 |
| Logical erase blocks | 0 |

The final statistics include an additional onboard verification performed after the dual backup and initial final runtime status capture.

No FRAM write or logical erase requests were recorded during B8.7 qualification.

## 13. Final recovered watchdog status

The final status captured before the additional onboard verification established:

- Watchdog running and healthy.
- Callback/check count: 1002/1002.
- Heartbeat/check age: 186 ms.
- Zero mutex, scheduling and timing faults.
- Zero lock misses and watchdog errors.
- Zero pending or consumed fault injections.
- Zero health or infrastructure invalidations.
- Zero ordinary session expirations.
- Restoration state IDLE.
- No active restoration session.
- WRITE_ENABLED=0.

## 14. Qualification limitations

The following remain outside the demonstrated qualification scope:

- Independent verification of physical SRAM clearing.
- Exact autonomous session invalidation latency.
- Actual LPWORK scheduler-stall behavior.
- Exhaustive worst-case LPWORK stack utilization.
- Independent reproduction of the committed firmware build.
- Identification of the recurring NSH startup file-open failure.
- Physical FRAM write qualification.
- Flight qualification.

The recurring startup message remains:

`nsh: sysinit: fopen failed: 2`

The missing file has not been identified. No blocking effect was observed during the documented tests.

The heartbeat injection tests simulate timestamp staleness rather than physically suspending the watchdog scheduler.

Driver statistics represent recorded operation requests and are not independent electrical bus measurements.

## 15. Qualification conclusion

All four primary heartbeat injection scenarios passed.

All eight persistent fault command rejection tests passed.

Autonomous and foreground logical restoration session invalidation were demonstrated.

Cold restart and normal SRAM staging recovery passed.

Final onboard FRAM verification passed.

Two independent final FRAM captures matched the original reference image.

B8.7 hardware qualification is accepted.

Physical FRAM writes remain disabled and unauthorized.

## 16. Checkpoint disposition

Preserve the qualified implementation and this report on:

`diagnostic/fram-restore-fault-injection`

Do not publish private FRAM binary images or raw capture logs.

No NuttX changes are required.

No release tag is assigned at this checkpoint.

Next milestone:

B8.8 — Consolidated watchdog fault-injection assessment.

Subsequent milestone:

B9 — Final Stage B regression and release freeze.
