# DiagFRAM06C1A-R1 — Engineering Release Record

**Date:** December 13, 2026  
**Status:** Frozen; bench-qualified SRAM-only diagnostic firmware  
**Tag:** `v1.15.4-1.0.5`

## 1. Scope

Isolated FRAM diagnostic firmware for the original 3DR Pixhawk FMUv2, STM32F42x revision Y (1 MiB safe flash limit). This release stages and validates a complete 16 KiB restoration image in SRAM without enabling physical FRAM writes. It is not flight firmware.

## 2. Source baseline

| Item | Value |
|---|---|
| Repository | https://github.com/krbeverx/PX4-Autopilot |
| Branch | `diagnostic/fram-restore` |
| Tag | `v1.15.4-1.0.5` |
| PX4 commit | `76651dec9216571759158cde7b466f286984dbe7` |
| Annotated tag object | `d0d661c496c2be26c44e5f2fe15d8255468c5feb` |
| NuttX commit | `1828e4173e0a0d8a93046e0c4147464b8310b7f3` |
| NuttX tag | `ramtron-fram-stats-verified` |
| PX4 / NuttX versions | 1.15.4 / 12.12.0 |
| Build target | `px4_fmu-v2_framdiag` |
| Toolchain | GNU GCC 13.2.1 20231009 |
| Qualified build timestamp | Dec 13 2026 11:48:29 |

Remote branch and dereferenced tag were verified to resolve to the same PX4 commit. Independent recursive clone verified all recorded submodule revisions and a clean tracked tree.

## 3. Architecture and safeguards

- Raw isolation active; default SPI FRAM device 0x00020000; no FTL/BCH partitions registered.
- Geometry: 32-byte blocks, 32-byte erase units, 512 blocks, 16,384-byte capacity. BIOC_PARTINFO: sector size 32, count 512, start 0.
- Restoration states: IDLE, RECEIVING, VALIDATED. Commands: begin, block, validate, status, abort.
- SRAM image buffer 16,384 bytes and 64-byte receipt bitmap. Duplicate, malformed, incomplete and incorrect-CRC images are rejected. Out-of-order valid blocks are accepted.
- Per-command mutex; canonical direct restore dispatch avoids negative-index option parsing ambiguity.
- Expected image CRC is fixed to the original reference. Host utility checks reference SHA256 and firmware identity.
- WRITE_ENABLED=0; no arm or commit capability. Diagnostic allowlist excludes destructive commands.
- Dedicated diagnostic ROMFS; normal flight startup bypassed. Executable inspections found no mavlink_main, commander_main, pwm_out_main, px4io_main or cdcacm_autostart_main symbols.

## 4. Qualification results

### Development firmware A–G

| Test | Scope | Result |
|---|---|---|
| A | Isolation, geometry, startup baseline, read verification | PASS |
| B | Basic staging, reset, abort, incomplete image and duplicate rejection | PASS |
| C | R1 parser correction, invalid indices/hex/length, unsupported commands, out-of-order blocks | PASS |
| D | Complete host-driven staging, 512 ACKs, correct CRC | PASS |
| E | Deliberately corrupted image rejected; counters unchanged | PASS |
| F | Cold power cycle resets observable staging state | PASS |
| G | Two final physical captures match original SHA256 | PASS |

### Tagged release R1–R7

| Test | Scope | Result |
|---|---|---|
| R1 | Exact firmware identity and startup baseline | PASS |
| R2 | Single/multi-block read verification, zero mismatches | PASS |
| R3 | V6 identity checks and 20/20 communication probes | PASS |
| R4 | 512 blocks staged; VALIDATED; CRC 1f40fa9e | PASS |
| R5 | CRC aa260c7c rejected; state reset to IDLE; counters unchanged | PASS |
| R6 | Cold power cycle resets observable state and counters | PASS |
| R7 | Two identical physical captures match original SHA256; final counters verified | PASS |

Final post-reboot counters after two captures: 1,600 block read calls, 2,048 blocks read, 1,600 byte read calls, 65,536 bytes read. All block write and logical erase counters zero. Final restoration state IDLE, received 0, required 512, CRC 00000000, WRITE_ENABLED=0.

The earlier COM6 access failure was resolved by releasing the serial port; successful retry completed R7.

## 5. Build verification

| Region | Qualified release | Independent build |
|---|---:|---:|
| FLASH (1,032,192 bytes available) | 344,044 B | 344,052 B |
| FLASH utilization | 33.33% | 33.33% |
| Remaining FLASH | 688,148 B | 688,140 B |
| SRAM | 37,096 B | 37,096 B |
| SRAM utilization | 18.87% | 18.87% |
| CCSRAM | 0 B | 0 B |
| Exit code | 0 | 0 |

Independent executable contained all six expected diagnostic markers and none of the five checked flight entry points. The eight-byte flash difference has not been conclusively attributed. Independent compilation is verified; byte-identical reproducibility and independent hardware qualification are not established.

## 6. Archive and integrity manifest

Archive root: `C:\PX4-Firmware`.

| File | SHA256 |
|---|---|
| `PX4-v1.15.4-1.0.5-FMUv2-DiagFRAM06C1A-R1.px4` | `d60bfa127202f08dd822ed671ff262302da2703b23c62969234e16ccff0de045` |
| `PX4-v1.15.4-1.0.5-FMUv2-DiagFRAM06C1A-R1-independent.px4` | `52a2eb55723a9c9f549de2fbd9dd49ff17a9e64a9747e9a9bacec015da5df37b` |
| `fram_stage_v6.py` | `47e26ba17f0a7deb21a898d1a85174dc27a554560cfec99f4b463232acd137b5` |

Verified checksum manifests: `DiagFRAM06C1A-R1-firmware.sha256`, `DiagFRAM06C1A-R1-host.sha256`.

Build logs: `DiagFRAM06C1A-R1-release-build.log`, `DiagFRAM06C1A-R1-independent-build.log`.

V6 is separately archived, not part of the frozen firmware tag. Its exact branch identity check intentionally restricts use with detached-HEAD builds. V4 and V5 remain in the tagged source.

## 7. Original physical FRAM reference

- Capacity: 16,384 bytes.
- NuttX CRC32: `1f40fa9e` (initial zero, no final XOR).
- Standard CRC32: `b4142818`.
- SHA256: `40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a`.
- Zero bytes: 15,445; FF bytes: 0.

| Archive | Location |
|---|---|
| Original verified backup | `C:\PX4-Firmware\FRAM-backups\20261213T001020_811451Z` |
| Secondary original backup (separate physical disk) | `D:\PX4-FRAM-Reference-Original` |
| Development final backup | `C:\PX4-Firmware\FRAM06C1A-Final\20261213T183303_472255Z` |
| Tagged release final backup | `C:\PX4-Firmware\FRAM06C1A-R1-Release-Final\20261213T192000_784609Z` |
| Release communication probe log | `C:\PX4-Firmware\FRAM-staging\20261213T191125_112553Z` |
| Release negative CRC log | `C:\PX4-Firmware\FRAM-staging\20261213T191338_172003Z` |

Preserve both original backup copies. Matching final SHA256 and zero observed driver write/erase requests support preservation of the original image throughout qualification.

## 8. Rollback and repository preservation

- Diagnostic rollback: hardware-qualified v1.15.4-1.0.5 firmware listed above.
- Normal parameter-storage reference: hardware-qualified v1.15.4-1.0.2 FMUv2 firmware; not a flight qualification.
- Independent verification repository: `~/PX4/PX4-FRAM06C1A-Verification`. Preserve unchanged; do not flash its independent binary as a qualified release.
- Development repository: `~/PX4/PX4-Autopilot-1.15.4`. Start subsequent work on a new branch; do not move the frozen tag.

## 9. Known limitations and next phase

- Physical restoration and raw multi-block writes remain disabled in this release and unqualified.
- Per-command locking does not provide session ownership or full concurrency qualification. Some pre-dispatch errors may leave a session active.
- Expected restoration CRC is specific to this board's reference image.
- Cold reboot demonstrates reset of observable state, not forensic clearing of every SRAM byte.
- RAMTRON counters record requests, not independently verified successful physical transfers.
- Recurring NSH startup `fopen failed: 2` remains unresolved but did not prevent testing.
- Normal flight firmware regression build/testing remains outstanding.

Next: DiagFRAM06C1B guarded restoration design, including session ownership, explicit authorization, timeout/invalidation, isolation revalidation, independent readback and interrupted-write recovery. Failure after writing begins must not be treated as rollback merely by returning to IDLE. No physical write test is authorized by this release record.

Subsequent phases: DiagFRAM06C2 raw single/multi-block write qualification; DiagFRAM06C3 original image restoration and normal PX4 parameter retention verification.

## 10. Evidence basis

This record consolidates user-reported terminal output, source review and qualification results from the engineering conversation. It is not a fresh inspection of the local archive or hardware. The technical freeze is complete; saving this record into the local archive is the remaining documentation action.
