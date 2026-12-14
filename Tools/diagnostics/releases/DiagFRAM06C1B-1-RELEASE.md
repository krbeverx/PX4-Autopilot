# DiagFRAM06C1B-1 Release Record

**Date:** 2026-12-13 (local time)
**Status:** Hardware-qualified SRAM-only diagnostic firmware; physical writes disabled.
**Release:** v1.15.4-1.0.6

## Purpose and scope

Introduce exclusive token-based session ownership for staging the original 16 KiB FMUv2 FRAM image in SRAM. Preserve raw-device isolation and prevent physical FRAM writes. This is a bench diagnostic release, not flight firmware.

## Source baseline

| Item | Value |
|---|---|
| PX4 branch | diagnostic/fram-restore-guarded |
| PX4 commit | `e8dc340ce125b4728ad60df3a789f7572a47cf48` |
| Annotated tag | `v1.15.4-1.0.6` |
| Tag object | `3958c90ee09c4042c38ed36abbf74c7ee31ee0dc` |
| NuttX commit | `1828e4173e0a0d8a93046e0c4147464b8310b7f3` |
| NuttX version | 12.12.0 |
| Build target | `px4_fmu-v2_framdiag` |
| Hardware | 3DR Pixhawk 1, PX4_FMU_V2, STM32F42x Rev Y |

Remote branch and dereferenced tag verified against the qualified commit. NuttX unchanged from the previous milestone.

## Implementation

- One active restoration session, identified by a 32-character lowercase hexadecimal token.
- Mutex-protected command processing; competing or unauthorized requests rejected without altering the owner's session.
- Owner payload errors invalidate the session. Authorized abort clears staged state.
- SRAM image: 16,384 bytes; block size: 32 bytes; block count: 512; bitmap: 64 bytes.
- Validation requires complete image and expected NuttX CRC32 `1f40fa9e`.
- Raw isolation active; no FTL/BCH partitions registered. No arm or physical commit operation. `WRITE_ENABLED=0`.
- Host V7 included in tagged source; V8 separately archived and qualified against tagged firmware identity.

## Hardware qualification

Tagged firmware build timestamp: Dec 13 2026 16:50:47. All tests below passed on the bench unit with actuators disconnected.

| Test | Result |
|---|---|
| R1 | Firmware identity, raw geometry, isolation and idle startup verified |
| R2 | Competing ownership, unauthorized commands, noncanonical syntax and authorized abort verified |
| R3 | V8 communication probe: 20/20 |
| R4 | 512-block valid staging, CRC validation and authorized abort; 1.99 s staging |
| R5 | Corrupted image CRC `aa260c7c` rejected; session reset |
| R6 | Cold restart clears staged state; prior token rejected without an active session |
| R7 | Two independent final FRAM captures identical to original reference |

Final state: IDLE; blocks received 0; CRC 00000000; SESSION_ACTIVE=0; WRITE_ENABLED=0.

Final RAMTRON counters: 1,600 block read calls, 2,048 blocks read, 1,600 byte read calls, 65,536 bytes read. All block write and logical erase counters zero, including maximum write blocks.

Original FRAM reference: 16,384 bytes; NuttX CRC32 `1f40fa9e`; standard CRC32 `b4142818`; SHA256 `40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a`.

Final captures match this SHA256. Original reference backups and test captures are retained privately; do not publish raw FRAM images or serial logs containing tokens or image data.

## Independent source and build verification

Independent recursive clone: `~/PX4/PX4-FRAM06C1B-1-Verification`. Exact tagged PX4 and NuttX commits verified, 36/36 recursive submodules present and matching. No tracked modifications; only untracked `.venv/` after build. Build exit code 0.

| Region | Qualified | Independent |
|---|---:|---:|
| Flash | 344,548 B (33.38%) | 344,532 B (33.38%) |
| SRAM | 37,096 B (18.87%) | 37,096 B (18.87%) |
| CCSRAM | 0 B | 0 B |
| Remaining flash | 687,644 B | 687,660 B |

ELF inspection: all ten expected diagnostic strings present; all four required entry points present at matching addresses; five prohibited flight entry points absent. Seven restoration variables match qualified addresses and sizes, totaling 16,510 bytes. Independent flash size is 16 bytes smaller; cause not established. Independent build is not byte-identical and has not been flashed or hardware-tested.

## Archive and checksums

Archive directory: `C:\PX4-Firmware`.

| Artifact | SHA256 |
|---|---|
| `PX4-v1.15.4-1.0.6-FMUv2-DiagFRAM06C1B-1.px4` | `662389851117443710c857601c83243c9fc85d1839b56b565100ced0cc2936ad` |
| `PX4-v1.15.4-1.0.6-FMUv2-DiagFRAM06C1B-1-independent.px4` | `7f23f7e427d0edd250239d85f3403e0874f89f9ce9b5ca989495d76ef319e442` |
| `fram_stage_v8.py` | `a70d68f557da579fb4338d0639ad587f2bdf135fec2c5d961e03ec2c78ef4e87` |

Firmware and host checksum manifests passed verification. Retained files:

- `DiagFRAM06C1B-1-firmware.sha256`
- `DiagFRAM06C1B-1-host.sha256`
- `DiagFRAM06C1B-1-release-build.log`
- `DiagFRAM06C1B-1-independent-build.log`
- `DiagFRAM06C1B-1-build.log` (development)

Private final capture directory: `FRAM06C1B-1-Release-Final/20261214T001915_976817Z` (UTC timestamp).

## Limitations and next milestone

Session tokens provide transaction ownership, not authentication or permanent replay protection. Simultaneous concurrency has not been stress-tested. Session expiration and authorization lifecycle are not implemented. Some parser-level errors may preserve an active session. V8's strict branch check may reject detached-HEAD builds. Recurring NSH startup `fopen failed: 2` remains unresolved. Normal flight firmware regression and physical raw-write qualification are outstanding. Zero observed write counters and identical captures establish preservation for the tested runs, not a general proof of all possible execution paths.

Next: DiagFRAM06C1B-2, authorization, timeout and invalidation, with physical writes still disabled. Subsequent milestones cover guarded physical restoration and readback, hardware qualification and recovery, raw single/multi-block write testing, and return to normal parameter storage firmware.

Preserve the qualified tag and independent verification directory unchanged. Commit this release record separately on the development branch. No physical FRAM writes are authorized by this release.
