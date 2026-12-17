# DiagFRAM06C1B-2B — Scheduling Failure Qualification

## 1. Qualification disposition

- Qualification ID: B8.6
- Completion date: 2026-12-17
- Hardware: Original 3DR Pixhawk 1
- Platform: PX4 FMUv2
- Firmware target: px4_fmu-v2_framfault
- Result: PASS
- Physical FRAM writes authorized: NO

All scheduling failure hardware qualification acceptance criteria have been satisfied. Original FRAM contents remain unchanged.

## 2. Objective

Qualify the watchdog response to a simulated callback rescheduling failure, including:

- Terminal scheduling fault detection and latching.
- Autonomous restoration session invalidation.
- Deferred invalidation when the restoration mutex is unavailable.
- Persistent rejection of restoration operations following a terminal failure.
- Terminal LPWORK stack sampling.
- Cold restart recovery.
- Preservation of original FRAM contents.

## 3. Configuration identification

### PX4 repository

- Branch: diagnostic/fram-restore-fault-injection
- Qualified commit: d26ccfeb1fcfd1e2954c0b350b520e61686f1514
- Preceding implementation commit: b188ad695360b125af02b15451295b0247a7bc88
- Stage B baseline checkpoint: b15241eafc8b3a39e0653195cc39684d37ca5e72

### NuttX repository

- Version: NuttX 12.12.0
- Commit: 1828e4173e0a0d8a93046e0c4147464b8310b7f3
- Reference: ramtron-fram-stats-verified
- NuttX source modifications during B8.6: None

### Qualified firmware

Filename:

DiagFRAM06C1B-2B-DeferredCleanup-d26ccfeb1f-FMUv2.px4

SHA-256:

256042e834ccf0aabc24c020e13f6afbe2de6f33c39b341e5c0f97bc3059afe7

Build configuration:

- Build date: December 16, 2026, 19:05:15
- Compiler: GCC 13.2.1
- Flash utilization: 352656 bytes (34.17%)
- Static SRAM utilization: 37288 bytes (18.97%)
- MCU silicon revision: Y

## 4. Build target isolation

| Target | Raw isolation | Fault injection |
|---|---|---|
| px4_fmu-v2_default | Disabled | Disabled |
| px4_fmu-v2_framdiag | Enabled | Disabled |
| px4_fmu-v2_framfault | Enabled | Enabled |

Compiler definitions and ELF diagnostic strings were inspected to confirm target isolation.

Three-target build results before the final clean fault-target rebuild:

| Target | Flash bytes | SRAM bytes |
|---|---:|---:|
| default | 995216 | 22764 |
| framdiag | 349848 | 37224 |
| framfault | 352648 | 37288 |

The final clean framfault build increased flash utilization by eight bytes. The qualified archived firmware is the final clean build.

## 5. Fault injection design

Scheduling failure injection is restricted to the framfault target using PX4_DIAG_FRAM_FAULT_INJECTION.

The one-shot injection substitutes -EIO for the next watchdog callback rescheduling operation.

The simulated failure follows the common terminal scheduling failure handling path.

Terminal handling:

1. Latch the scheduling fault.
2. Stop normal watchdog rescheduling.
3. Attempt nonblocking acquisition of the restoration mutex.
4. Invalidate an active restoration session if the mutex is available.
5. Record a cleanup miss if the mutex is unavailable.
6. Perform terminal stack sampling.
7. Reject subsequent health-enforcing operations until restart.

If terminal cleanup cannot acquire the mutex, the next health-enforcing command invalidates the active session before rejecting the operation.

The fault status command is observational and does not perform normal health enforcement when infrastructure and geometry are valid.

No physical FRAM write operation is enabled.

## 6. Diagnostic commands

Fault-target-only commands:

- mtd fault status
- mtd fault schedule once
- mtd fault schedule hold 750
- mtd fault hold 750
- mtd fault hold 2500

The combined scheduling and mutex-hold command publishes a one-shot scheduling failure request while retaining ownership of the restoration mutex for a nominal 750 ms interval.

The nominal hold duration is not a guaranteed upper execution-time bound.

Invalid combined-command arguments were rejected without scheduling a fault.

## 7. Watchdog configuration

| Parameter | Value |
|---|---:|
| Work queue | LPWORK |
| Callback interval | 250 ms |
| Stale threshold | 2000 ms |
| Session inactivity timeout | 30 s |
| Maximum session lifetime | 300 s |
| Configured LPWORK stack | 1632 bytes |
| Observed adjusted stack capacity | 1576 bytes |

## 8. Hardware qualification results

### 8.1 Healthy baseline

PASS.

Raw isolation was active. Watchdog operation was healthy, with no fault latches, scheduling injections, cleanup errors or stack sampling errors.

### 8.2 IDLE scheduling failure

PASS.

A scheduling failure was injected with no active restoration session.

Observed results:

- Scheduling injections: 1
- Scheduling result: -5 (-EIO)
- Scheduling fault: 1
- Scheduling errors: 1
- Watchdog running: 0
- Watchdog healthy: 0
- Terminal cleanup operations: 0
- Terminal cleanup misses: 0
- Health invalidations: 0
- Restoration state: IDLE

Subsequent health-enforcing commands were rejected.

### 8.3 Autonomous terminal cleanup

PASS.

An active restoration session containing one staged block was established before injecting a scheduling failure.

Observed results:

- Scheduling injections: 1
- Scheduling result: -5
- Scheduling errors: 1
- Terminal cleanup operations: 1
- Terminal cleanup misses: 0
- Health invalidations: 1
- Restoration state: IDLE
- Blocks received: 0
- Session active: 0
- Last invalidation reason: Watchdog scheduling failure

The first observational status following the failure confirmed that autonomous invalidation had occurred.

### 8.4 Forced terminal stack sampling

PASS.

Autonomous cleanup was requalified using the final firmware.

The terminal callback occurred outside the normal periodic stack sampling cadence.

Observed results:

- Terminal stack samples: 1
- Terminal stack errors: 0
- Observed stack consumption: 284 bytes

One earlier session expired normally before the successful injection test. That expiration was distinguishable from scheduling-failure invalidation in the diagnostic counters.

### 8.5 Deferred terminal cleanup

PASS.

The combined scheduling failure and mutex-hold command was used to force terminal cleanup contention.

The initial test did not establish that the restoration session remained active at injection time because the inactivity timeout had elapsed between commands. That attempt was classified as inconclusive.

The continuous-command retest eliminated the intervening operator delay.

Before injection:

- Restoration state: RECEIVING
- Blocks received: 1
- Session active: 1
- Watchdog healthy: 1
- Watchdog callbacks: 404
- Successful checks: 404

Combined injection results:

| Diagnostic | Observed |
|---|---:|
| Requested hold duration | 750 ms |
| Measured hold duration | 751219 us |
| Callback delta | 1 |
| Successful check delta | 0 |
| Lock miss delta | 1 |
| Scheduling injection delta | 1 |
| Scheduling error delta | 1 |
| Terminal cleanup delta | 0 |
| Terminal cleanup miss delta | 1 |
| Health invalidation delta | 0 |
| Terminal stack sample delta | 1 |
| Terminal stack error delta | 0 |
| Scheduling fault latched | 1 |
| Pending injection after hold | 0 |
| Scheduling result | -5 |
| Timing fault latched | 0 |
| WRITE_ENABLED | 0 |

The first observational status after injection confirmed:

- Restoration state: RECEIVING
- Blocks received: 1
- Session active: 1
- Watchdog running: 0
- Watchdog healthy: 0
- Health invalidations: 0
- Watchdog expirations: 0
- Command expirations: 0

The subsequent health-enforcing command was rejected due to the scheduling failure.

The following observational status confirmed:

- Restoration state: IDLE
- Blocks received: 0
- Session active: 0
- Health invalidations: 1
- Last invalidation reason: Watchdog scheduling failure

This demonstrated deferred invalidation following terminal cleanup mutex contention.

The terminal callback coincided with the periodic stack sampling cadence. Exactly one terminal sample was recorded.

### 8.6 Fault persistence and rejection

PASS.

The scheduling fault remained latched for more than four minutes following the terminal callback.

The following operations were rejected:

- New restoration session.
- Block submission using the previous session token.
- Watchdog restart.
- Additional one-shot scheduling injection.
- Additional combined scheduling and mutex-hold injection.
- Additional mutex-hold
