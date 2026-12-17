# DiagFRAM06C1B-2B — Final Release Closure

## 1. Release identification

| Property | Value |
|---|---|
| Release | v1.15.4-1.0.7 |
| Closure date | 2026-12-17 |
| Milestone | DiagFRAM06C1B-2B |
| Description | Autonomous Watchdog Qualification |
| Qualified PX4 commit | ba59d91d1dd684c7498ba9a76ac533e21a46655e |
| NuttX commit | 1828e4173e0a0d8a93046e0c4147464b8310b7f3 |
| Annotated tag object | 0806c4385bba30033f1c4e642444af8564c3a20a |
| Release documentation commit | 3bc00feedb46c7de531e774b0d5015a7eaa8ae8b |
| Development branch | diagnostic/fram-restore-authorization |

## 2. Supporting release documentation

Primary report:

Tools/diagnostics/releases/DiagFRAM06C1B-2B-RELEASE.md

SHA256:

faf029d8bb400bc49f52c49ded6e526469d180cf1793d42e3f40e01552d32703

This closure addendum records the completion of release publication and independent build verification without modifying the original release report.

## 3. Release publication

The annotated release tag v1.15.4-1.0.7 was successfully created and published to GitHub.

The remote annotated tag and its dereferenced commit were verified.

The tag points directly to the qualified firmware source commit rather than the subsequent documentation commit.

The release documentation and acceptance test utilities were published separately on the development branch.

## 4. Independent build verification

Independent repository:

~/PX4/PX4-FRAM06C1B-2B-Verification

The tagged source was independently retrieved using a recursive Git clone.

Verification confirmed:

- Detached HEAD at the qualified PX4 commit.
- Exact release tag v1.15.4-1.0.7.
- Correct NuttX submodule revision.
- No missing or mismatched recursive submodules.
- Independent Python virtual environment.
- Successful compilation of px4_fmu-v2_framdiag.
- Correct embedded PX4 commit.
- Correct generated release tag metadata.
- Correct generated NuttX version metadata.
- No reported tracked source modifications.

The untracked .venv directory is an expected local build environment artifact.

### Build resource comparison

| Resource | Acceptance build | Independent build |
|---|---:|---:|
| Flash used | 349840 B | 349816 B |
| Flash capacity | 1032192 B | 1032192 B |
| Flash utilization | 33.89% | 33.89% |
| Flash remaining | 682352 B | 682376 B |
| Static SRAM used | 37224 B | 37224 B |
| Static SRAM utilization | 18.93% | 18.93% |
| CCSRAM used | 0 B | 0 B |

The independent build uses 24 fewer flash bytes than the acceptance build. The precise cause of this difference has not been established.

Independent source retrieval and buildability are verified. Binary reproducibility is not claimed.

## 5. Generated version metadata

PX4_GIT_VERSION_STR:

ba59d91d1dd684c7498ba9a76ac533e21a46655e

PX4_GIT_TAG_STR:

v1.15.4-1.0.7

NUTTX_GIT_VERSION_STR:

1828e4173e0a0d8a93046e0c4147464b8310b7f3

NUTTX_GIT_TAG_STR:

v12.12.0

MAVLINK_LIB_GIT_VERSION_STR:

a3558d6b335d930fc01816fd168d16b3f38ed434

## 6. Independent release firmware archive

File:

C:\PX4-Firmware\PX4-v1.15.4-1.0.7-FMUv2-DiagFRAM06C1B-2B.px4

SHA256:

66f3b1780812076e0281b300001d4a8f006e2c520a74e9ef60db1d06a95f84a7

The archived firmware package was compared byte-for-byte against the independent build output.

Archive comparison: PASS.

Classification: BUILD-VERIFIED, NOT HARDWARE-TESTED.

The independently built tagged firmware was not flashed to the Pixhawk.

## 7. Hardware-qualified acceptance firmware

File:

C:\PX4-Firmware\DiagFRAM06C1B-2B-Acceptance-ba59d91d1d-framdiag.px4

SHA256:

edc67fbf89a9f427086c502e6afc51ac836ca942f1866a84e60724236d228ef7

Classification: HARDWARE-QUALIFIED FOR NON-DESTRUCTIVE BENCH DIAGNOSTICS.

This firmware was built before release tag creation and reports vendor version 1.0.6.

It remains the hardware-qualified Stage B acceptance artifact.

## 8. Final qualification disposition

| Qualification activity | Result |
|---|---|
| Autonomous watchdog qualification | PASS |
| Session expiration qualification | PASS |
| Mutex contention fault injection | PASS |
| Scheduling fault injection | PASS |
| Heartbeat fault injection | PASS |
| Stack utilization qualification | PASS |
| Three acceptance firmware builds | PASS |
| Compile-time diagnostic isolation | PASS |
| Final timing acceptance | PASS |
| Final FRAM integrity verification | PASS |
| Dual FRAM backup | PASS |
| Original FRAM preservation | PASS |
| Release documentation publication | PASS |
| Release tag publication | PASS |
| Independent recursive source retrieval | PASS |
| Independent tagged firmware build | PASS |
| Independent firmware archive verification | PASS |

Original FRAM reference SHA256:

40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a

The final acceptance backup matches the original reference image exactly.

All planned Stage B qualification and release verification activities are complete.

## 9. Limitations and restrictions

The limitations recorded in the primary release report and consolidated engineering assessment remain applicable.

In particular:

- The original V3 A8 timing anomaly remains unexplained.
- Independent binary reproducibility has not been established.
- The independent tagged firmware has not been hardware-tested.
- Raw physical FRAM write qualification has not been performed.
- Physical FRAM writes remain prohibited in the diagnostic firmware.
- Flight qualification has not been performed.

## 10. Stage C entry baseline

Future Stage C development shall begin from the published development branch, including this closure documentation.

The frozen v1.15.4-1.0.7 tag shall remain unchanged.

Stage C shall introduce guarded authorization, an ARMED state, authorization expiration, and simulated single-use authorization consumption.

Physical FRAM writes shall remain disabled throughout Stage C authorization qualification.

## 11. Final disposition

DiagFRAM06C1B-2B: CLOSED — PASS.

Release v1.15.4-1.0.7: FROZEN AND PUBLISHED.

Independent build verification: PASS.

Original FRAM contents: PRESERVED.

Qualification scope: NON-DESTRUCTIVE BENCH DIAGNOSTICS.

No additional Stage B functional testing, firmware compilation, or hardware flashing is planned.
