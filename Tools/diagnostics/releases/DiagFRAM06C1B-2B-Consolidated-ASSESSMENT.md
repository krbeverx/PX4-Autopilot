# DiagFRAM06C1B-2B — Consolidated Engineering Assessment

**Assessment date:** December 17, 2026
**Platform:** 3DR Pixhawk 1 / PX4 FMUv2
**Firmware baseline:** PX4 v1.15.4
**Qualification scope:** Non-destructive FRAM restoration session protection
**Disposition:** Accepted for Stage B release closeout

## 1. Executive Summary

Stage B implements and qualifies autonomous restoration session expiration, watchdog health enforcement, persistent fault latching and session invalidation.

The planned hardware fault-injection campaigns and consolidated source review have been completed. No release-blocking defect was identified within the reviewed non-destructive diagnostic scope.

Exploratory Stage B testing is concluded. Final release acceptance and independent build verification remain pending.

Physical FRAM writes remain disabled.

## 2. Configuration Identification

- PX4 branch: diagnostic/fram-restore-fault-injection
- PX4 checkpoint: 98c57a9480b2d03558f20213b6dfcd8cf91f4583
- Qualified heartbeat firmware source: 5b360f9befd480dafa41b037ed9d532e0912c6d2
- Stage B baseline checkpoint: b15241eafc8b3a39e0653195cc39684d37ca5e72
- NuttX commit: 1828e4173e0a0d8a93046e0c4147464b8310b7f3
- Processor: STM32F42x, revision Y
- Proposed release tag: v1.15.4-1.0.7

The proposed release tag has not yet been created.

## 3. Watchdog Configuration

| Parameter | Configuration |
|---|---:|
| Watchdog execution queue | LPWORK |
| Callback interval | 250 ms |
| Watchdog stale threshold | 2,000 ms |
| Session inactivity timeout | 30 seconds |
| Maximum session lifetime | 300 seconds |
| Injected heartbeat age | 2,500 ms |
| Configured LPWORK stack | 1,632 bytes |
| Observed adjusted stack | 1,576 bytes |
| Physical write authorization | Disabled |

Session expiration uses monotonic HRT timestamps. Watchdog health assessment independently evaluates callback heartbeat and successful restoration mutex check timestamps.

## 4. Qualification Summary

| Qualification area | Result |
|---|---|
| Command-driven session expiration | PASS |
| Autonomous session expiration | PASS |
| Session ownership enforcement | PASS |
| Maximum session lifetime | PASS |
| Temporary mutex contention | PASS |
| Prolonged mutex contention | PASS |
| Scheduling failure detection | PASS |
| Autonomous terminal cleanup | PASS |
| Deferred terminal cleanup | PASS |
| Callback heartbeat staleness | PASS |
| Foreground heartbeat staleness | PASS |
| Persistent fault latching | PASS |
| Faulted command rejection | PASS |
| Cold restart recovery | PASS |
| Stack instrumentation | PASS |
| Diagnostic target isolation | PASS |
| Consolidated source review | PASS within scope |
| Original FRAM preservation | PASS |

## 5. Supporting Qualification Records

The following documents contain detailed test procedures, hardware observations and acceptance evidence:

- DiagFRAM06C1B-2A-QUALIFICATION.md
- DiagFRAM06C1B-2B-CHECKPOINT.md
- DiagFRAM06C1B-2B-FaultHold-QUALIFICATION.md
- DiagFRAM06C1B-2B-ScheduleFault-QUALIFICATION.md
- DiagFRAM06C1B-2B-HeartbeatFault-QUALIFICATION.md

These records remain the authoritative detailed qualification evidence.

## 6. Fault Response Architecture

Temporary restoration mutex contention is tolerated while watchdog timing remains valid.

Prolonged contention causes a persistent timing fault when the successful-check timestamp exceeds its permitted age.

Scheduling failures latch a persistent fault and initiate nonblocking terminal cleanup.

If terminal cleanup cannot acquire the restoration mutex, session invalidation is deferred until foreground health enforcement.

Heartbeat staleness is detected through the common timing validation implementation.

Faulted restoration operations are rejected. Session reset does not clear persistent watchdog fault latches.

Cold restart recovery was successfully demonstrated.

## 7. Resource Utilization

| Qualification activity | Observed stack usage |
|---|---:|
| Stage B timing regression | 332 bytes |
| Mutex contention qualification | 316 bytes |
| Scheduling failure qualification | 284 bytes |
| Heartbeat staleness qualification | 324 bytes |

Maximum observed LPWORK stack utilization:

- Adjusted capacity: 1,576 bytes
- Maximum observed usage: 332 bytes
- Utilization: 21.07 percent
- Remaining capacity: 1,244 bytes
- Provisional acceptance threshold: 75 percent
- Threshold usage: 1,182 bytes
- Margin to threshold: 850 bytes
- Recorded stack sampling errors: zero

Retain the configured LPWORK stack allocation of 1,632 bytes.

Observed stack measurements do not establish exhaustive worst-case stack requirements.

### Latest qualified fault-injection build

- Flash: 354,264 bytes
- Flash utilization: 34.32 percent
- Static SRAM: 37,288 bytes
- SRAM utilization: 18.97 percent

## 8. Diagnostic Target Isolation

Three FMUv2 build targets are maintained.

| Feature | default | framdiag | framfault |
|---|---|---|---|
| Diagnostic raw isolation | No | Yes | Yes |
| Restoration session staging | No | Yes | Yes |
| Restoration watchdog | No | Yes | Yes |
| Deliberate fault injection | No | No | Yes |
| Diagnostic physical restoration | No | No | No |

The framdiag and framfault board configuration files are identical. Compile-time definitions distinguish the fault-injection implementation.

The normal default firmware retains its ordinary PX4 parameter storage functionality.

Diagnostic firmware is bench-only and is not flight-qualified.

## 9. Consolidated Source Review

The cumulative source delta was reviewed against the preserved Stage B baseline.

The complete current MTD translation unit was subsequently reviewed to examine unchanged code and interactions between restoration commands, watchdog execution and legacy MTD functions.

Source identity:

- File: src/systemcmds/mtd/mtd.cpp
- Lines: 3,220
- Size: 83,383 bytes
- Git blob: 570bcef3bc36f7dafa8679f6df501bcbc8dd0630
- SHA-256: f6255da0e2fcf9a2344693cee2c552c64de766dd729b61b95761f9dbfc2da9fd

Review coverage included:

- Compile-time feature isolation.
- Restoration mutex ownership and release.
- Critical section handling.
- Session reset and buffer clearing.
- Watchdog callback execution.
- Timestamp and deadline enforcement.
- Session token ownership.
- Image bounds and CRC validation.
- Terminal and deferred cleanup.
- Fault injection mutual exclusion.
- Foreground health enforcement.
- Diagnostic command allowlist.
- Physical-write command exclusion.
- Stack instrumentation.

No release-blocking defect was identified within the reviewed Stage B scope.

The review does not constitute formal verification or whole-firmware proof of physical-write exclusion.

## 10. FRAM Integrity

The original FRAM reference image was preserved throughout non-destructive Stage B testing.

| Property | Reference value |
|---|---|
| Capacity | 16,384 bytes |
| Block size | 32 bytes |
| Block count | 512 |
| NuttX CRC32 | 0x1f40fa9e |
| Standard CRC32 | 0xb4142818 |
| Diagnostic write requests | Zero |
| Diagnostic erase requests | Zero |

Original reference SHA-256:

40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a

Independent binary captures matched the original reference image.

The final heartbeat qualification backup was preserved under:

C:\PX4-Firmware\FRAM06C1B-2B-HeartbeatFault-Final\20261217T175109_949143Z

Original FRAM reference copies remain preserved on separate physical storage devices.

Raw FRAM images and associated capture logs are not intended for publication in the source repository.

## 11. Engineering Observations

| ID | Observation | Disposition |
|---|---|---|
| OBS-01 | Terminal cleanup may be deferred | Accepted architectural limitation |
| OBS-02 | Console output may retain restoration mutex | Monitor in future development |
| OBS-03 | Callback injection acknowledgment is asynchronous | Accepted protocol behavior |
| OBS-04 | Scheduling failure injection is simulated | Qualification limitation |
| OBS-05 | Combined fault command return code is insufficient evidence | Inspect diagnostic counters |
| OBS-06 | Fault hold duration is not a hard upper bound | Bench-only limitation |
| OBS-07 | Unchanged source initially unavailable | Resolved by complete source review |
| OBS-08 | Health-check-to-state-transition interval | Mandatory Stage C design consideration |
| OBS-09 | Legacy MTD write functions remain defined | Future defense-in-depth improvement |
| OBS-10 | Session token and CRC are not authentication | Documented limitation |

## 12. Remaining Qualification Limitations

The following remain outside completed Stage B qualification:

- Actual scheduler suspension and exhaustive internal work queue failures.
- Exact autonomous invalidation latency.
- Independent physical measurement of SRAM clearing.
- Exhaustive worst-case stack utilization.
- Physical FRAM restoration.
- Independent raw multi-block write qualification.
- Flight qualification.

The recurring NSH startup file-open error remains unidentified but was nonblocking during observed diagnostic testing.

These limitations do not require additional exploratory Stage B testing.

## 13. Mandatory Stage C Requirements

Stage C shall introduce ARMED authorization and simulated single-use consumption without enabling physical FRAM writes.

The implementation shall:

1. Preserve restoration session ownership enforcement.
2. Require validated image state before authorization.
3. Enforce watchdog health while holding the restoration mutex.
4. Enforce session inactivity and maximum lifetime deadlines.
5. Establish a bounded authorization lifetime.
6. Invalidate authorization on session reset, expiration or watchdog fault.
7. Prevent repeated authorization consumption.
8. Address asynchronous watchdog fault latching between health assessment and authorization consumption.
9. Preserve fail-closed behavior after terminal scheduling failure.
10. Maintain physical FRAM write exclusion.

Physical restoration shall require a separate engineering acceptance decision.

## 14. Final Stage B Closeout Plan

Exploratory fault-injection testing is complete.

Remaining release activities are limited to:

1. Integrate the qualified fault-injection development branch.
2. Build default, framdiag and framfault targets.
3. Verify final compile-time feature isolation.
4. Perform one complete framdiag timing regression.
5. Verify final FRAM integrity and independent binary captures.
6. Freeze the release documentation and firmware identities.
7. Publish the release tag and archive firmware.
8. Independently verify recursive clone and build reproducibility.

Repetition of the individual fault-injection campaigns is not required unless implementation changes or regression failures invalidate existing qualification evidence.

## 15. Engineering Disposition

Stage B exploratory testing: CLOSED.

Consolidated source safety review: ACCEPTED within non-destructive diagnostic scope.

Corrective Stage B source modifications: NONE IDENTIFIED.

Final release acceptance: PENDING.

Physical FRAM write authorization: PROHIBITED.

Flight qualification: NOT ESTABLISHED.

The qualified implementation is accepted for final Stage B release closeout.

---

End of consolidated engineering assessment.
