# DiagFRAM06C1B-2A — Qualification Record

**Date:** 2026-12-14
**Status:** Hardware qualification passed; development checkpoint, not a release.

## Configuration

- Hardware: original 3DR Pixhawk 1, PX4_FMU_V2, STM32F42x Rev Y.
- PX4 base: `653c98079c0068f8af6f9c5853094717eaffdfdb`.
- Branch: `diagnostic/fram-restore-authorization`.
- NuttX 12.12.0: `1828e4173e0a0d8a93046e0c4147464b8310b7f3` (unchanged).
- Target: `px4_fmu-v2_framdiag`.
- Development build: flash 345052 bytes (33.43%); SRAM 37096 bytes (18.87%).
- Qualified source: `src/systemcmds/mtd/mtd.cpp`, Git diff 107 insertions and 10 deletions; resulting abbreviated blob ID `e137ed9842`.
- Raw isolation active; zero registered partitions; geometry 32-byte blocks, 512 blocks, 16384 bytes.
- Physical writes disabled; SRAM-only staging.

## Implementation

HRT monotonic timestamps track session start and last authorized activity. Inactivity expires at 30 seconds; maximum lifetime expires at 300 seconds regardless of activity. Expiration is evaluated at restore command entry under the restore mutex. Accepted blocks and successful validation refresh inactivity. Status and unauthorized commands do not. Reset clears staging image, bitmap, token, CRC, counters and timestamps. No autonomous watchdog or physical restore is implemented.

## Hardware qualification

| Test | Result | Evidence |
|---|---|---|
| A1 Identity and isolation | PASS | Diagnostic target, raw isolation active, zero partitions |
| A2 Timing configuration | PASS | 30000 ms inactivity, 300000 ms lifetime |
| A3 Timing measurements | PASS | Session age and inactivity reported |
| A4 Inactivity expiration | PASS | Session reset and old token rejected |
| A5 Authorized block refresh | PASS | Automated, 49.01 s |
| A6 Unauthorized command | PASS | Automated, 34.01 s |
| A7 Status does not refresh | PASS | Automated, 34.01 s |
| A8 Maximum lifetime | PASS | Authorized activity every 10 s, expiration confirmed, 304.01 s |
| A9 Validated session expiration | PASS | Automated, 35.97 s |
| A10 Cold restart | PASS | One staged block before power cycle; IDLE, zero timestamps and old token rejected afterward |
| A11 FRAM integrity | PASS | CRC and counters verified; two final binary captures match original SHA256 |

Communication probe: 20/20 PASS. Automated timing tests: 457.01 seconds total. The automated JSON summary reports cold restart NOT TESTED because A10 was performed separately and passed manually.

## Final driver statistics

| Operation | Read calls | Blocks | Bytes |
|---|---:|---:|---:|
| Startup verification | 576 | 1024 | 32768 |
| Manual verification | 576 | 1024 | 32768 |
| Binary capture 1 | 512 | 512 | 16384 |
| Binary capture 2 | 512 | 512 | 16384 |
| Total | 2176 | 3072 | 98304 |

Observed totals match exactly. All write and logical erase counters are zero. Final restore state IDLE, blocks received 0, CRC 00000000, session active 0, age and inactivity 0, WRITE_ENABLED=0. Before the cold restart, automated qualification also reported 2304 read calls, 4096 blocks, 131072 bytes and zero write/erase counters.

## Artifact integrity and local evidence

| Artifact | SHA256 |
|---|---|
| `fram_timing_v1.py` | `48ce3ff859f0e351ae73ab1922813f0f4ec2f66a00a1ed17dbb5d0af9d964028` |
| `DiagFRAM06C1B-2A-FMUv2.px4` | `87cb029a55b864a469f50d0f0a116bc9ca4ed599dceb365eaa8012296b85ca53` |
| Original and final FRAM images | `40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a` |

Utility checksums match across Windows and repository copies. Firmware checksum matches across Windows and Ubuntu access. Final captures are each 16384 bytes with NuttX CRC32 `1f40fa9e`; both match the original reference SHA256.

Local evidence under `C:\PX4-Firmware`:

- Probe: `FRAM-timing\20261214T223435_636772Z`
- Automated qualification: `FRAM-timing\20261214T223559_667883Z` (timing.log and summary.json)
- Final captures: `FRAM06C1B-2A-Final\20261214T225731_401918Z`

Keep raw FRAM images and token-bearing console logs private; do not commit them.

## Limitations and checkpoint policy

- Qualified binary was built from uncommitted changes on the stated base; embedded Git hash is not a complete source identity. Incremental build timestamp was stale (Dec 13 2026 16:50:47). No independent clean rebuild of this checkpoint has been qualified.
- Expiration is command-driven only. Early dispatch failures may bypass checks; deadline crossings during processing and potential status timestamp underflow require follow-up.
- Simultaneous concurrency, autonomous expiration, watchdog health and authorization consumption are not qualified here.
- Recurring `nsh: sysinit: fopen failed: 2` remains unresolved and did not block tests.
- Minor indentation inconsistencies are retained to preserve tested source; formatting cleanup should be a separate change.
- No flight qualification or raw physical write qualification is claimed. No new release tag for Stage A.

## Next milestone

Stage B: autonomous LPWORK watchdog, nominal 250 ms interval, nonblocking mutex acquisition, heartbeat and scheduling health checks, autonomous invalidation and diagnostic counters. Retain command-entry checks and keep physical writes disabled. Stage C will address authorization and simulated single-use consumption before any physical restoration milestone.
