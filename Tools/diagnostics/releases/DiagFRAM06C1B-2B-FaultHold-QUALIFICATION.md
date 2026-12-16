# DiagFRAM06C1B-2B — Mutex Contention Fault-Injection Qualification

## 1. Qualification Disposition

- Qualification date: December 16, 2026
- Milestone: B8.5
- Hardware qualification: PASS
- Physical FRAM writes: PROHIBITED
- Restore write authorization: DISABLED
- Release classification: Bench-only diagnostic checkpoint
- Release tag: Not assigned

## 2. Hardware Configuration

| Parameter | Value |
|---|---|
| Flight controller | 3DR Pixhawk 1 |
| Hardware architecture | PX4_FMU_V2 |
| Hardware type | V2 |
| Hardware version | 0x90008 |
| Hardware revision | 0x000 |
| MCU | STM32F42x Rev. Y |
| Safe flash capacity | 1 MiB |
| FRAM capacity | 16384 bytes |
| FRAM block size | 32 bytes |
| FRAM block count | 512 |
| SD card | Removed |
| Actuators | Disconnected |
| Console | USB CDC ACM / COM6 |

## 3. Source Configuration

PX4 branch:

`diagnostic/fram-restore-fault-injection`

PX4 hardware-qualified commit:

`945f1bec7e0b4c7dc669e4871dca36c2cdf5cbcb`

NuttX commit:

`1828e4173e0a0d8a93046e0c4147464b8310b7f3`

NuttX reference:

`ramtron-fram-stats-verified`

Baseline autonomous watchdog checkpoint:

`b15241eafc8b3a39e0653195cc39684d37ca5e72`

Fault-injection target configuration commit:

`d43b12360df26349ef7ea9b456e5aa6827a3ab7c`

Repository verification:

- Working tree clean.
- Git diff whitespace check passed.
- Local and remote hardware-qualified commit hashes match.
- NuttX submodule unchanged.

## 4. Firmware Configuration

| Parameter | Value |
|---|---|
| PX4 version | 1.15.4 |
| Vendor version | 1.0.6 |
| NuttX version | 12.12.0 |
| Build target | px4_fmu-v2_framfault |
| Build variant | framfault |
| Toolchain | GNU GCC 13.2.1 |
| Build timestamp | Dec 16 2026 10:26:32 |
| Flash usage | 350848 bytes |
| SRAM usage | 37224 bytes |
| Flash utilization | 33.99% |
| SRAM utilization | 18.93% |

Firmware package:

`DiagFRAM06C1B-2B-FaultHold-945f1bec7e-FMUv2.px4`

Firmware SHA-256:

`809265966d8eaa4c35ee0c489d45612c30c5aaea6f61c153887ea4aab90d5ab9`

The firmware was rebuilt from the committed source using a clean target build directory. The installed firmware reported the expected PX4 commit, NuttX commit, build variant and build timestamp.

## 5. Fault-Injection Isolation

The fault-injection implementation is restricted to the framfault target using:

- PX4_DIAG_FRAM_WRITETEST
- PX4_DIAG_FRAM_FAULT_INJECTION

Three-target compilation and binary inspection verified that fault-injection command strings were absent from the default and framdiag firmware targets.

The framfault target retains raw FRAM isolation and does not register FTL or BCH partitions.

No physical FRAM write functionality was enabled.

## 6. Watchdog Configuration

| Parameter | Value |
|---|---|
| Worker queue | LPWORK |
| Watchdog interval | 250 ms |
| Stale-check threshold | 2000 ms |
| Session inactivity timeout | 30000 ms |
| Maximum session lifetime | 300000 ms |
| Configured LPWORK stack | 1632 bytes |
| Adjusted stack capacity | 1576 bytes |
| Provisional stack acceptance limit | 75% |

The watchdog uses nonblocking mutex acquisition. Restore commands use blocking mutex acquisition.

Temporary mutex contention is tolerated. Extended contention exceeding the stale-check threshold results in a latched timing fault.

## 7. Qualification Results

| Test | Description | Result |
|---|---|---|
| B8.5A | Initial hardware baseline | PASS |
| B8.5B | Invalid argument rejection | PASS |
| B8.5C | Short mutex contention | PASS |
| B8.5D | Watchdog recovery | PASS |
| B8.5E | Concurrent command execution | PASS with limitation |
| B8.5F | Extended mutex contention | PASS |
| B8.5G | Active session invalidation | PASS |
| B8.5H | Fail-closed enforcement | PASS |
| B8.5I | Cold restart and transaction recovery | PASS |
| B8.5J | Final FRAM integrity | PASS |

### 7.1 Invalid Argument Rejection

The following invalid operations were rejected:

- Missing hold duration.
- Unsupported 100 ms hold.
- Unsupported 5000 ms hold.
- Unsupported fault subcommand.
- Unexpected fault status arguments.

No additional FRAM accesses, watchdog faults or session changes were observed.

### 7.2 Mutex Contention Measurements

| Test | Requested ms | Measured ms | Callbacks | Checks | Lock misses | Timing fault |
|---|---:|---:|---:|---:|---:|---:|
| Short hold | 750 | 751.328 | 3 | 0 | 3 | 0 |
| Concurrent short hold | 750 | 751.569 | 3 | 0 | 3 | 0 |
| Extended hold | 2500 | 2501.313 | 10 | 0 | 10 | 1 |

The watchdog continued executing during all three mutex holds.

Both short holds recovered without latching a fault.

The extended hold latched the watchdog timing fault.

### 7.3 Concurrent Command Execution

Verified NSH command syntax:

`mtd fault hold 750 &; mtd restore status`

The background fault task executed successfully, followed by successful foreground restore status reporting.

The observed heartbeat age was 28 ms and successful-check age was 781 ms.

These observations support correct mutex serialization. Foreground mutex waiting time was not independently measured.

### 7.4 Active Session Invalidation

Before extended contention:

- Restore state: RECEIVING.
- Blocks received: 1.
- Session active: 1.
- Watchdog healthy: 1.

Following extended contention:

- Restore state: IDLE.
- Blocks received: 0.
- Session active: 0.
- CRC32: 00000000.
- Session timestamps: Reset.
- Watchdog timing fault: 1.
- Watchdog healthy: 0.
- Health invalidations: 1.
- Watchdog expirations: 0.
- Command expirations: 0.

The recorded invalidation reason was Watchdog timing failure.

Logical session invalidation was verified. Physical clearing of every SRAM staging byte was not independently inspected.

### 7.5 Fail-Closed Enforcement

Following the latched timing fault:

| Operation | Result |
|---|---|
| Begin new restore session | Rejected |
| Submit block using invalidated token | Rejected |
| Restart watchdog | Rejected |
| Execute additional fault hold | Rejected |

Successful watchdog checks resumed without clearing the latched fault.

No additional health invalidations or lock misses were observed during the rejection tests.

### 7.6 Final Pre-Restart Accounting

| Parameter | Value |
|---|---:|
| Watchdog callbacks | 4430 |
| Successful checks | 4414 |
| Lock misses | 16 |
| Unaccounted callbacks | 0 |
| Health invalidations | 1 |
| Infrastructure invalidations | 0 |
| Normal session expirations | 0 |
| Stack samples | 1108 |
| Peak stack usage | 284 bytes |
| Stack sampling errors | 0 |

### 7.7 Cold Restart Recovery

A complete hardware power cycle cleared the latched timing fault.

The correct firmware identity was confirmed after restart.

The watchdog returned to a healthy state with all fault flags clear.

A new restore transaction was successfully started and aborted.

Restore state returned to IDLE with no active session.

## 8. Final FRAM Integrity

Raw isolation remained ACTIVE.

Configuration result was zero.

No FTL or BCH partitions were registered.

| Parameter | Final result |
|---|---|
| Raw capacity | 16384 bytes |
| Single-block reads | 512/512 |
| Multi-block reads | 64 |
| Read mismatches | 0 |
| Single-block CRC32 | 1f40fa9e |
| Multi-block CRC32 | 1f40fa9e |
| Zero bytes | 15445 |
| FF bytes | 0 |
| Verification | PASS |

Two independent binary captures were identical and matched the original FRAM reference SHA-256.

Original and final reference SHA-256:

`40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a`

NuttX CRC32:

`1f40fa9e`

Original reference standard CRC32:

`b4142818`

Final backup directory:

`C:\PX4-Firmware\FRAM06C1B-2B-FaultHold-Final\20261216T185926_997773Z`

Raw FRAM images and capture logs are retained privately and are not included in the Git repository.

## 9. Final RAMTRON Driver Accounting

| Operation | Calls | Blocks | Bytes |
|---|---:|---:|---:|
| Startup verification | 576 | 1024 | 32768 |
| Manual verification | 576 | 1024 | 32768 |
| Binary capture 1 | 512 | 512 | 16384 |
| Binary capture 2 | 512 | 512 | 16384 |
| Expected total |
