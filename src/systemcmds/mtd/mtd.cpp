/****************************************************************************
 *
 *   Copyright (c) 2013-2021 PX4 Development Team. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 * 3. Neither the name PX4 nor the names of its contributors may be
 *    used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 ****************************************************************************/

/**
 * @file mtd.c
 *
 * mtd service and utility app.
 *
 * @author Lorenz Meier <lm@inf.ethz.ch>
 */

#include <px4_platform_common/px4_config.h>
#include <px4_platform_common/log.h>
#include <px4_platform_common/module.h>
#include <px4_platform_common/spi.h>
#include <px4_platform_common/px4_mtd.h>
#include <px4_platform_common/getopt.h>

#include <inttypes.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <math.h>
#include <fcntl.h>
#include <sys/mount.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <pthread.h>

#if defined(PX4_DIAG_FRAM_WRITETEST)
#include <drivers/drv_hrt.h>
#include <nuttx/wqueue.h>
#include <nuttx/clock.h>
#include <nuttx/irq.h>
#include <nuttx/arch.h>
#include <nuttx/sched.h>
#endif

#include <nuttx/spi/spi.h>
#include <nuttx/mtd/mtd.h>
#include <nuttx/fs/nxffs.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/drivers/drivers.h>
#include <nuttx/mtd/ramtron.h>
#include <crc32.h>

#include <arch/board/board.h>

#include "systemlib/px4_macros.h"
#include <parameters/param.h>

#include <board_config.h>

extern "C" __EXPORT int mtd_main(int argc, char *argv[]);

static int mtd_status(void)
{
	int ret = 0;
	bool running = false;

	unsigned int num_instances;

	mtd_instance_s **instances = px4_mtd_get_instances(&num_instances);

	if (instances) {
		for (unsigned int i = 0; i < num_instances; ++i) {
			if (instances[i] != nullptr && instances[i]->mtd_dev) {

				unsigned long blocksize;
				unsigned long erasesize;
				unsigned long neraseblocks;
				unsigned int  blkpererase;
				unsigned int  nblocks;
				unsigned int  partsize;

				ret = px4_mtd_get_geometry(instances[i], &blocksize, &erasesize, &neraseblocks, &blkpererase, &nblocks, &partsize);

				if (ret == 0) {

					PX4_INFO("Flash Geometry of instance %i:", i);

					printf("  blocksize:      %lu\n", blocksize);
					printf("  erasesize:      %lu\n", erasesize);
					printf("  neraseblocks:   %lu\n", neraseblocks);
					printf("  No. partitions: %u\n", instances[i]->n_partitions_current);
                                        // DiagFRAM01A: Display initialization diagnostics.

                                        printf("\n  --- MTD Diagnostics ---\n");

                                        printf("  Device ID:       0x%08lx\n",
                                               (unsigned long)instances[i]->devid);

                                        printf("  Raw capacity:    %lu bytes\n",
                                               erasesize * neraseblocks);

                                        printf("  Manifest:        %s\n",
                                               instances[i]->using_default_manifest ?
                                               "DEFAULT" : "BOARD");

                                        printf("  Requested parts: %u\n",
                                               instances[i]->n_partitions_requested);

                                        printf("  Config result:   %d\n",
                                               instances[i]->config_result);

					printf("  Raw isolation:   %s\n",
					       instances[i]->raw_isolated ?
					       "ACTIVE" : "INACTIVE");

                                        if (instances[i]->partition_block_counts != nullptr &&
					    instances[i]->partition_names != nullptr) {
					    for (unsigned p = 0;
					         p < instances[i]->n_partitions_requested;
					         p++) {

					        int blocks =
					            instances[i]->partition_block_counts[p];

					        printf("  Requested partition %u:\n", p);

					        printf("    Name:   %s\n",
					               instances[i]->partition_names[p] ?
					               instances[i]->partition_names[p] :
					               "(null)");

					        printf("    Blocks: %d\n", blocks);

					        printf("    Bytes:  %lu\n",
					               (unsigned long)blocks * blocksize);
					    }
					}

					printf("  -----------------------\n\n");

					unsigned int  totalnblocks = 0;
					unsigned int  totalpartsize = 0;

					for (unsigned int p = 0; p < instances[i]->n_partitions_current; p++) {
						FAR struct mtd_geometry_s geo;
						ret = instances[i]->part_dev[p]->ioctl(instances[i]->part_dev[p], MTDIOC_GEOMETRY, (unsigned long)((uintptr_t)&geo));
						printf("    partition: %u:\n", p);
						printf("     name:   %s\n", instances[i]->partition_names[p]);
						printf("     blocks: %" PRIu32 " (%lu bytes)\n", geo.neraseblocks, erasesize * geo.neraseblocks);
						totalnblocks += geo.neraseblocks;
						totalpartsize += erasesize * geo.neraseblocks;
					}

					printf("  Device size: %u Blocks (%u bytes)\n", totalnblocks, totalpartsize);
					printf("  TOTAL SIZE: %u KiB\n", totalpartsize  / 1024);
				}

				running |= true;
			}
		}
	}

	if (!running) {
		PX4_INFO("MTD driver not started");
		return 1;
	}

	return ret;
}


/****************************************************************************
 * DiagFRAM04: Read-only raw FRAM verification
 ****************************************************************************/

static int mtd_verify(const mtd_instance_s &instance)
{
    struct mtd_dev_s *dev = instance.mtd_dev;

    if (dev == nullptr ||
        dev->ioctl == nullptr ||
        dev->bread == nullptr) {
        PX4_ERR("MTD device unavailable");
        return 1;
    }

    struct mtd_geometry_s geo {};

    int ret = dev->ioctl(
        dev, MTDIOC_GEOMETRY,
        (unsigned long)((uintptr_t)&geo));

    if (ret < 0) {
        PX4_ERR("Geometry query failed: %d", ret);
        return 1;
    }

    printf("\nFRAM Verification\n");
    printf("-------------------------------\n");

    printf("Device ID:       0x%08lx\n",
           (unsigned long)instance.devid);

    printf("Block size:      %lu bytes\n",
           (unsigned long)geo.blocksize);

    printf("Erase size:      %lu bytes\n",
           (unsigned long)geo.erasesize);

    printf("Erase blocks:    %lu\n",
           (unsigned long)geo.neraseblocks);

    const unsigned long capacity =
        (unsigned long)geo.erasesize *
        geo.neraseblocks;

    printf("Capacity:        %lu bytes\n", capacity);

    constexpr unsigned BLOCK_SIZE = 32;
    constexpr unsigned CHUNK_BLOCKS = 8;
    constexpr unsigned CHUNK_SIZE =
        BLOCK_SIZE * CHUNK_BLOCKS;

    if (geo.blocksize != BLOCK_SIZE ||
        geo.erasesize != BLOCK_SIZE ||
        geo.neraseblocks != 512) {
        PX4_ERR("Unexpected FRAM geometry");
        return 1;
    }

    const unsigned total_blocks =
        capacity / BLOCK_SIZE;

    struct partition_info_s info {};

    ret = dev->ioctl(
        dev, BIOC_PARTINFO,
        (unsigned long)((uintptr_t)&info));

    if (ret < 0) {
        PX4_ERR("BIOC_PARTINFO failed: %d", ret);
        return 1;
    }

    printf("\nBIOC_PARTINFO:\n");

    printf("  Sector size:   %lu bytes\n",
           (unsigned long)info.sectorsize);

    printf("  Sector count:  %lu\n",
           (unsigned long)info.numsectors);

    printf("  Start sector:  %lu\n",
           (unsigned long)info.startsector);

    if (info.sectorsize != BLOCK_SIZE ||
        info.numsectors != total_blocks ||
        info.startsector != 0) {
        PX4_ERR("Partition geometry mismatch");
        return 1;
    }

    uint8_t single[BLOCK_SIZE];
    uint8_t multi[CHUNK_SIZE];

    uint32_t crc_single = 0;
    uint32_t crc_multi = 0;

    unsigned single_reads = 0;
    unsigned multi_reads = 0;
    unsigned mismatches = 0;
    unsigned zero_bytes = 0;
    unsigned ff_bytes = 0;

    printf("\nReading FRAM...\n");

    for (unsigned block = 0;
         block < total_blocks;
         block += CHUNK_BLOCKS) {

        unsigned count = total_blocks - block;

        if (count > CHUNK_BLOCKS) {
            count = CHUNK_BLOCKS;
        }

        ssize_t result = dev->bread(
            dev, block, count, multi);

        if (result != (ssize_t)count) {
            PX4_ERR("Multi-block read failed at %u",
                    block);
            return 1;
        }

        multi_reads++;

        crc_multi = crc32part(
            multi,
            count * BLOCK_SIZE,
            crc_multi);

        for (unsigned j = 0; j < count; j++) {

            result = dev->bread(
                dev, block + j, 1, single);

            if (result != 1) {
                PX4_ERR("Single-block read failed at %u",
                        block + j);
                return 1;
            }

            single_reads++;

            crc_single = crc32part(
                single,
                BLOCK_SIZE,
                crc_single);

            if (memcmp(single,
                       multi + j * BLOCK_SIZE,
                       BLOCK_SIZE) != 0) {

                mismatches++;

                printf("Mismatch at block %u\n",
                       block + j);
            }

            for (unsigned k = 0;
                 k < BLOCK_SIZE; k++) {

                if (single[k] == 0x00) {
                    zero_bytes++;
                }

                if (single[k] == 0xFF) {
                    ff_bytes++;
                }
            }
        }
    }

    printf("\nRead verification:\n");

    printf("  Single blocks: %u/%u\n",
           single_reads, total_blocks);

    printf("  Multi reads:   %u\n", multi_reads);
    printf("  Data checked:  %lu bytes\n", capacity);
    printf("  Mismatches:    %u\n", mismatches);

    printf("  Single CRC32:  0x%08lx\n",
           (unsigned long)crc_single);

    printf("  Multi CRC32:   0x%08lx\n",
           (unsigned long)crc_multi);

    printf("  Zero bytes:    %u\n", zero_bytes);
    printf("  0xFF bytes:    %u\n", ff_bytes);

    bool uniform_data =
        zero_bytes == capacity ||
        ff_bytes == capacity;

    if (uniform_data) {
        PX4_WARN("Entire device contains uniform data");
    }

    bool passed =
        single_reads == total_blocks &&
        mismatches == 0 &&
        crc_single == crc_multi &&
        !uniform_data;

    printf("\nRESULT: %s\n",
           passed ? "PASS" : "FAIL");

    return passed ? 0 : 1;
}


#if defined(PX4_DIAG_FRAM_WRITETEST)

static int mtd_dump(const mtd_instance_s &instance)
{
    constexpr unsigned BLOCK_SIZE = 32;
    constexpr unsigned BLOCK_COUNT = 512;
    constexpr unsigned CAPACITY = BLOCK_SIZE * BLOCK_COUNT;

    struct mtd_dev_s *dev = instance.mtd_dev;

    // Independently enforce raw isolation.
    if (instance.raw_isolated != 1 ||
        instance.config_result != 0 ||
        instance.n_partitions_current != 0 ||
        dev == nullptr) {

        PX4_ERR("FRAM DUMP: Raw isolation not established");
        return 1;
    }

    if (dev->ioctl == nullptr ||
        dev->bread == nullptr) {

        PX4_ERR("FRAM DUMP: Device interface unavailable");
        return 1;
    }

    // Verify physical geometry.
    struct mtd_geometry_s geo {};

    int ret = dev->ioctl(
        dev,
        MTDIOC_GEOMETRY,
        (unsigned long)((uintptr_t)&geo));

    if (ret != 0) {
        PX4_ERR("FRAM DUMP: Geometry query failed: %d", ret);
        return 1;
    }

    if (geo.blocksize != BLOCK_SIZE ||
        geo.erasesize != BLOCK_SIZE ||
        geo.neraseblocks != BLOCK_COUNT) {

        PX4_ERR("FRAM DUMP: Unexpected geometry");
        return 1;
    }

    // Independently verify sector information.
    struct partition_info_s info {};

    ret = dev->ioctl(
        dev,
        BIOC_PARTINFO,
        (unsigned long)((uintptr_t)&info));

    if (ret != 0) {
        PX4_ERR("FRAM DUMP: BIOC_PARTINFO failed: %d", ret);
        return 1;
    }

    if (info.sectorsize != BLOCK_SIZE ||
        info.numsectors != BLOCK_COUNT ||
        info.startsector != 0) {

        PX4_ERR("FRAM DUMP: Sector geometry mismatch");
        return 1;
    }

    uint8_t data[BLOCK_SIZE];
    char hex[BLOCK_SIZE * 2 + 1];

    static constexpr char digits[] =
        "0123456789abcdef";

    uint32_t crc = 0;

    printf("\nFRAM_DUMP_BEGIN\n");
    printf("BLOCK_SIZE=%u\n", BLOCK_SIZE);
    printf("BLOCK_COUNT=%u\n", BLOCK_COUNT);
    printf("CAPACITY=%u\n", CAPACITY);

    for (unsigned block = 0;
         block < BLOCK_COUNT;
         block++) {

        ssize_t result = dev->bread(
            dev, block, 1, data);

        if (result != 1) {

            printf("FRAM_DUMP_ABORT\n");

            PX4_ERR("FRAM DUMP: Read failed at block %u",
                    block);

            return 1;
        }

        crc = crc32part(
            data,
            BLOCK_SIZE,
            crc);

        // Convert binary data to hexadecimal.
        for (unsigned j = 0; j < BLOCK_SIZE; j++) {

            hex[j * 2] =
                digits[data[j] >> 4];

            hex[j * 2 + 1] =
                digits[data[j] & 0x0F];
        }

        hex[BLOCK_SIZE * 2] = '\0';

        printf("BLOCK %04u %s\n", block, hex);
    }

    printf("CRC32=%08lx\n", (unsigned long)crc);
    printf("FRAM_DUMP_END\n");

    return 0;
}


/*
 * DiagFRAM06C1A
 * Non-destructive FRAM restoration staging.
 * No physical FRAM writes are implemented.
 */

static constexpr unsigned RESTORE_BLOCK_SIZE = 32;
static constexpr unsigned RESTORE_BLOCK_COUNT = 512;
static constexpr unsigned RESTORE_CAPACITY =
    RESTORE_BLOCK_SIZE * RESTORE_BLOCK_COUNT;

static constexpr uint32_t RESTORE_EXPECTED_CRC =
    0x1f40fa9eUL;

// DiagFRAM06C1B-2: Session timing limits.
// All HRT timestamps and durations are in microseconds.

static constexpr hrt_abstime RESTORE_IDLE_TIMEOUT_US =
    30ULL * 1000000ULL;

static constexpr hrt_abstime RESTORE_MAX_LIFETIME_US =
    300ULL * 1000000ULL;

// DiagFRAM06C1B-2B: Autonomous watchdog configuration.

static constexpr unsigned RESTORE_WATCHDOG_INTERVAL_MS =
    250;

static constexpr hrt_abstime RESTORE_WATCHDOG_STALE_US =
    2000ULL * 1000ULL;

enum class RestoreState : uint8_t {
    Idle,
    Receiving,
    Validated
};

static pthread_mutex_t restore_mutex =
    PTHREAD_MUTEX_INITIALIZER;

static void restore_latch_mutex_fault();

class RestoreLock
{
public:
    RestoreLock()
        : _locked(false)
    {
        const int result =
            pthread_mutex_lock(&restore_mutex);

        if (result == 0) {
            _locked = true;

        } else {
            restore_latch_mutex_fault();
        }
    }

    ~RestoreLock()
    {
        if (_locked) {

            const int result =
                pthread_mutex_unlock(&restore_mutex);

            if (result != 0) {
                restore_latch_mutex_fault();
            }
        }
    }

    bool locked() const
    {
        return _locked;
    }

    RestoreLock(const RestoreLock &) = delete;
    RestoreLock &operator=(const RestoreLock &) = delete;

private:
    bool _locked;
};

static RestoreState restore_state = RestoreState::Idle;

static uint8_t restore_image[RESTORE_CAPACITY];

static uint8_t restore_bitmap[RESTORE_BLOCK_COUNT / 8];

static unsigned restore_received = 0;
static uint32_t restore_crc = 0;
static constexpr unsigned RESTORE_TOKEN_LENGTH = 32;

static char restore_token[RESTORE_TOKEN_LENGTH + 1] {};

static hrt_abstime restore_started_at = 0;
static hrt_abstime restore_last_activity_at = 0;

// Persistent watchdog infrastructure.
// Watchdog metadata is protected by short critical sections.

static struct work_s restore_watchdog_work {};

static bool restore_watchdog_running = false;
static bool restore_watchdog_seen_callback = false;

static hrt_abstime restore_watchdog_started_at = 0;
static hrt_abstime restore_watchdog_heartbeat = 0;

static hrt_abstime restore_watchdog_last_check = 0;
static bool restore_watchdog_seen_check = false;
static uint32_t restore_watchdog_checks = 0;

static uint32_t restore_watchdog_callbacks = 0;

static uint32_t restore_watchdog_lock_misses = 0;
static uint32_t restore_watchdog_mutex_errors = 0;
static uint32_t restore_watchdog_schedule_errors = 0;

// Terminal scheduling failure cleanup diagnostics.
// Protected by short critical sections.

static uint32_t restore_watchdog_schedule_cleanups = 0;
static uint32_t restore_watchdog_schedule_cleanup_misses = 0;
#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)

// One-shot scheduling failure injection.
// Protected by short critical sections.

static bool restore_fault_schedule_pending = false;
static uint32_t restore_fault_schedule_injections = 0;
static int restore_fault_schedule_last_result = 0;

// One-shot heartbeat staleness injection.
// Protected by short critical sections.

static constexpr hrt_abstime
    RESTORE_FAULT_HEARTBEAT_AGE_US =
        2500ULL * 1000ULL;

enum class RestoreHeartbeatInjection : uint8_t {
    None,
    Callback,
    Foreground
};

static RestoreHeartbeatInjection
    restore_fault_heartbeat_pending =
        RestoreHeartbeatInjection::None;

static uint32_t
    restore_fault_heartbeat_callback_injections = 0;

static uint32_t
    restore_fault_heartbeat_foreground_injections = 0;

static uint32_t
    restore_fault_heartbeat_skipped = 0;

static hrt_abstime
    restore_fault_heartbeat_original_age = 0;

static hrt_abstime
    restore_fault_heartbeat_injected_age = 0;

static hrt_abstime
    restore_fault_heartbeat_check_age = 0;

#endif // PX4_DIAG_FRAM_FAULT_INJECTION

// LPWORK stack high-water diagnostics.
// Protected by short critical sections.

static constexpr uint32_t
    RESTORE_WATCHDOG_STACK_SAMPLE_DIVISOR = 4;

static bool restore_watchdog_stack_valid = false;

static uint32_t restore_watchdog_stack_size = 0;
static uint32_t restore_watchdog_stack_used = 0;
static uint32_t restore_watchdog_stack_samples = 0;
static uint32_t restore_watchdog_stack_errors = 0;
static uint32_t restore_watchdog_terminal_stack_samples = 0;
static uint32_t restore_watchdog_terminal_stack_errors = 0;

// Persistent watchdog fault latches.
// Cleared only by firmware restart.

static bool restore_watchdog_mutex_fault = false;
static bool restore_watchdog_schedule_fault = false;
static bool restore_watchdog_timing_fault = false;

// Expiration metadata is protected by restore_mutex.

static uint32_t restore_watchdog_expirations = 0;
static uint32_t restore_command_expirations = 0;
static uint32_t restore_health_invalidations = 0;
static uint32_t restore_infrastructure_invalidations = 0;

static const char *restore_last_expiration_reason = "NONE";

// Record an unexpected mutex failure.
//
// Do not acquire restore_mutex or modify
// session state from this function.

static void restore_latch_mutex_fault()
{
    irqstate_t flags = enter_critical_section();

    restore_watchdog_mutex_errors++;
    restore_watchdog_mutex_fault = true;

    leave_critical_section(flags);
}

static void restore_reset()
{
    memset(restore_image, 0, sizeof(restore_image));
    memset(restore_bitmap, 0, sizeof(restore_bitmap));
    memset(restore_token, 0, sizeof(restore_token));

    restore_received = 0;
    restore_crc = 0;

    restore_started_at = 0;
    restore_last_activity_at = 0;

    restore_state = RestoreState::Idle;
}

// Caller must hold restore_mutex.
static const char *restore_expiration_reason(
    hrt_abstime now)
{
    if (restore_state == RestoreState::Idle) {
        return nullptr;
    }

    if (now < restore_started_at ||
        now < restore_last_activity_at) {

        return "Invalid monotonic timestamp";
    }

    if ((now - restore_started_at) >=
        RESTORE_MAX_LIFETIME_US) {

        return "Maximum session lifetime exceeded";
    }

    if ((now - restore_last_activity_at) >=
        RESTORE_IDLE_TIMEOUT_US) {

        return "Session inactivity timeout";
    }

    return nullptr;
}

// Caller must hold restore_mutex.
static const char *restore_expire_if_needed(
    hrt_abstime now)
{
    const char *reason =
        restore_expiration_reason(now);

    if (reason != nullptr) {
        restore_reset();
    }

    return reason;
}

// DiagFRAM06C1B-2B: Autonomous session expiration.
//
// Runs in NuttX LPWORK context.
// No physical FRAM access or console output.

static bool restore_watchdog_timestamp_invalid(
    hrt_abstime now,
    hrt_abstime previous)
{
    if (now < previous) {
        return true;
    }

    return (now - previous) >=
           RESTORE_WATCHDOG_STALE_US;
}

// Caller must hold a critical section.
//
// Evaluate watchdog timestamps without modifying
// session state.

static bool restore_watchdog_timing_invalid_locked(
    hrt_abstime now)
{
    if (!restore_watchdog_running) {
        return false;
    }

    const hrt_abstime callback_reference =
        restore_watchdog_seen_callback ?
        restore_watchdog_heartbeat :
        restore_watchdog_started_at;

    const hrt_abstime check_reference =
        restore_watchdog_seen_check ?
        restore_watchdog_last_check :
        restore_watchdog_started_at;

    return restore_watchdog_timestamp_invalid(
               now, callback_reference) ||
           restore_watchdog_timestamp_invalid(
               now, check_reference);
}

// Sample the current LPWORK thread's stack high-water mark.
//
// Do not call while holding restore_mutex or a critical
// section. The TCB pointer is local to this function.

static void restore_watchdog_sample_stack(bool terminal)
{
    size_t capacity = 0;
    size_t used = 0;
    bool valid = false;

#if defined(CONFIG_STACK_COLORATION)

    struct tcb_s *tcb = nxsched_get_tcb(getpid());

    if (tcb != nullptr) {

        capacity = tcb->adj_stack_size;

        if (capacity > 0 && capacity <= UINT32_MAX) {

            used = up_check_tcbstack(tcb);

            valid = used > 0 && used <= capacity;
        }
    }

#endif

    irqstate_t flags = enter_critical_section();

    if (!valid ||
        (restore_watchdog_stack_samples != 0 &&
         capacity != restore_watchdog_stack_size)) {

        restore_watchdog_stack_errors++;
        restore_watchdog_stack_valid = false;

        if (terminal) {
            restore_watchdog_terminal_stack_errors++;
        }


    } else {

        restore_watchdog_stack_size =
            (uint32_t)capacity;

        if (used > restore_watchdog_stack_used) {

            restore_watchdog_stack_used =
                (uint32_t)used;
        }

        restore_watchdog_stack_samples++;
        if (terminal) {
            restore_watchdog_terminal_stack_samples++;
        }

        restore_watchdog_stack_valid =
            restore_watchdog_stack_errors == 0;
    }

    leave_critical_section(flags);
}

// Best-effort terminal cleanup following a scheduling failure.
//
// The scheduling fault must already be latched.
// Never block LPWORK waiting for restore_mutex.

static void restore_watchdog_schedule_cleanup()
{
    const int lock_result =
        pthread_mutex_trylock(&restore_mutex);

    if (lock_result == 0) {

        if (restore_state != RestoreState::Idle) {

            restore_reset();

            restore_health_invalidations++;
            restore_last_expiration_reason =
                "Watchdog scheduling failure";

            irqstate_t flags = enter_critical_section();

            restore_watchdog_schedule_cleanups++;

            leave_critical_section(flags);
        }

        const int unlock_result =
            pthread_mutex_unlock(&restore_mutex);

        if (unlock_result != 0) {
            restore_latch_mutex_fault();
        }

    } else if (lock_result == EBUSY) {

        irqstate_t flags = enter_critical_section();

        restore_watchdog_schedule_cleanup_misses++;

        leave_critical_section(flags);

    } else {
        restore_latch_mutex_fault();
    }
}

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)

// Consume a pending scheduling failure exactly once.

static bool restore_fault_consume_schedule()
{
    irqstate_t flags = enter_critical_section();

    const bool inject = restore_fault_schedule_pending;

    if (inject) {
        restore_fault_schedule_pending = false;
        restore_fault_schedule_injections++;
        restore_fault_schedule_last_result = -EIO;
    }

    leave_critical_section(flags);

    return inject;
}

// Consume a heartbeat injection for the specified path.
//
// Caller must hold a critical section.
//
// Modify only the recorded heartbeat timestamp.
// Do not latch faults directly or modify session state.

static bool restore_fault_consume_heartbeat_locked(
    RestoreHeartbeatInjection mode,
    hrt_abstime now)
{
    if (mode == RestoreHeartbeatInjection::None ||
        restore_fault_heartbeat_pending != mode) {

        return false;
    }

    // Consume the request exactly once, even if its
    // preconditions are no longer satisfied.

    restore_fault_heartbeat_pending =
        RestoreHeartbeatInjection::None;

    if (!restore_watchdog_running ||
        !restore_watchdog_seen_callback ||
        !restore_watchdog_seen_check ||
        restore_watchdog_mutex_fault ||
        restore_watchdog_schedule_fault ||
        restore_watchdog_timing_fault ||
        restore_fault_schedule_pending ||
        now < RESTORE_FAULT_HEARTBEAT_AGE_US ||
        restore_watchdog_timing_invalid_locked(now)) {

        restore_fault_heartbeat_skipped++;

        return false;
    }

    // Existing timing validation has established that
    // both timestamps are valid and below the stale
    // threshold. Record the evidence before injection.

    restore_fault_heartbeat_original_age =
        now - restore_watchdog_heartbeat;

    restore_fault_heartbeat_check_age =
        now - restore_watchdog_last_check;

    restore_watchdog_heartbeat =
        now - RESTORE_FAULT_HEARTBEAT_AGE_US;

    restore_fault_heartbeat_injected_age =
        now - restore_watchdog_heartbeat;

    if (mode == RestoreHeartbeatInjection::Callback) {

        restore_fault_heartbeat_callback_injections++;

    } else {

        restore_fault_heartbeat_foreground_injections++;
    }

    return true;
}

#endif // PX4_DIAG_FRAM_FAULT_INJECTION

static void restore_watchdog_callback(void *arg)
{
    (void)arg;

    const hrt_abstime now = hrt_absolute_time();

    irqstate_t flags = enter_critical_section();

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    restore_fault_consume_heartbeat_locked(
        RestoreHeartbeatInjection::Callback,
        now);
#endif

    if (restore_watchdog_timing_invalid_locked(now)) {
        restore_watchdog_timing_fault = true;
    }

    restore_watchdog_heartbeat = now;
    restore_watchdog_seen_callback = true;

    restore_watchdog_callbacks++;

    const bool sample_stack =
        ((restore_watchdog_callbacks - 1U) %
         RESTORE_WATCHDOG_STACK_SAMPLE_DIVISOR) == 0;

    leave_critical_section(flags);

    const int lock_result =
        pthread_mutex_trylock(&restore_mutex);

    if (lock_result == 0) {

        const char *fault_reason = nullptr;

        flags = enter_critical_section();

        if (restore_watchdog_schedule_fault) {
            fault_reason = "Watchdog scheduling failure";

        } else if (restore_watchdog_mutex_fault) {
            fault_reason = "Watchdog mutex failure";

        } else if (restore_watchdog_timing_fault) {
            fault_reason = "Watchdog timing failure";
        }

        leave_critical_section(flags);

        if (fault_reason != nullptr) {

            if (restore_state != RestoreState::Idle) {

                restore_reset();

                restore_health_invalidations++;
                restore_last_expiration_reason =
                    fault_reason;
            }

        } else {

            const char *reason =
                restore_expire_if_needed(
                    hrt_absolute_time());

            if (reason != nullptr) {
                restore_watchdog_expirations++;
                restore_last_expiration_reason =
                    reason;
            }
        }

        const hrt_abstime checked_at =
            hrt_absolute_time();

        const int unlock_result =
            pthread_mutex_unlock(&restore_mutex);

        flags = enter_critical_section();

        if (unlock_result == 0) {

            const hrt_abstime check_reference =
                restore_watchdog_seen_check ?
                restore_watchdog_last_check :
                restore_watchdog_started_at;

            if (restore_watchdog_timestamp_invalid(
                    checked_at,
                    check_reference)) {

                restore_watchdog_timing_fault = true;
            }

            if (restore_watchdog_timestamp_invalid(
                    checked_at, now)) {

                restore_watchdog_timing_fault = true;
            }

            restore_watchdog_last_check = checked_at;
            restore_watchdog_seen_check = true;
            restore_watchdog_checks++;

        } else {
            restore_watchdog_mutex_errors++;
            restore_watchdog_mutex_fault = true;
        }

        leave_critical_section(flags);

    } else {

        flags = enter_critical_section();

        if (lock_result == EBUSY) {
            restore_watchdog_lock_misses++;

        } else {
            restore_watchdog_mutex_errors++;
            restore_watchdog_mutex_fault = true;
        }

        leave_critical_section(flags);
    }

    // Reschedule only after releasing the restore mutex
    // and leaving all critical sections.

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    const int ret = restore_fault_consume_schedule() ?
                    -EIO :
#else
    const int ret =
#endif
        work_queue(
            LPWORK,
            &restore_watchdog_work,
            restore_watchdog_callback,
            nullptr,
            MSEC2TICK(RESTORE_WATCHDOG_INTERVAL_MS));

    flags = enter_critical_section();

    if (ret != 0) {
        restore_watchdog_running = false;
        restore_watchdog_schedule_errors++;
        restore_watchdog_schedule_fault = true;
    }

    leave_critical_section(flags);

    // No subsequent callback is guaranteed following
    // a scheduling failure. Attempt terminal cleanup
    // without blocking LPWORK.

    if (ret != 0) {
        restore_watchdog_schedule_cleanup();
    }
    // Stack measurement is observational and occurs
    // outside the restore mutex and critical sections.
    //
    // Always sample following terminal scheduling failure
    // because no subsequent callback is guaranteed.

    if (sample_stack || ret != 0) {
        restore_watchdog_sample_stack(ret != 0);
    }

}

// Consistent snapshot of watchdog metadata.
struct RestoreWatchdogSnapshot {
    bool running;
    bool seen_callback;
    bool seen_check;

    bool mutex_fault;
    bool schedule_fault;
    bool timing_fault;

    hrt_abstime started_at;
    hrt_abstime heartbeat;
    hrt_abstime last_check;

    uint32_t callbacks;
    uint32_t checks;
    uint32_t lock_misses;
    uint32_t mutex_errors;
    uint32_t schedule_errors;
    uint32_t schedule_cleanups;
    uint32_t schedule_cleanup_misses;

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    bool fault_schedule_pending;
    uint32_t fault_schedule_injections;
    int fault_schedule_last_result;

    RestoreHeartbeatInjection fault_heartbeat_pending;

    uint32_t fault_heartbeat_callback_injections;
    uint32_t fault_heartbeat_foreground_injections;
    uint32_t fault_heartbeat_skipped;

    hrt_abstime fault_heartbeat_original_age;
    hrt_abstime fault_heartbeat_injected_age;
    hrt_abstime fault_heartbeat_check_age;
#endif

    bool stack_valid;

    uint32_t stack_size;
    uint32_t stack_used;
    uint32_t stack_samples;
    uint32_t stack_errors;
    uint32_t terminal_stack_samples;
    uint32_t terminal_stack_errors;

};

static RestoreWatchdogSnapshot restore_watchdog_snapshot()
{
    RestoreWatchdogSnapshot snapshot {};

    irqstate_t flags = enter_critical_section();

    snapshot.running = restore_watchdog_running;
    snapshot.seen_callback = restore_watchdog_seen_callback;
    snapshot.seen_check = restore_watchdog_seen_check;

    snapshot.mutex_fault = restore_watchdog_mutex_fault;
    snapshot.schedule_fault = restore_watchdog_schedule_fault;
    snapshot.timing_fault = restore_watchdog_timing_fault;

    snapshot.started_at = restore_watchdog_started_at;
    snapshot.heartbeat = restore_watchdog_heartbeat;
    snapshot.last_check = restore_watchdog_last_check;

    snapshot.callbacks = restore_watchdog_callbacks;
    snapshot.checks = restore_watchdog_checks;
    snapshot.lock_misses = restore_watchdog_lock_misses;
    snapshot.mutex_errors = restore_watchdog_mutex_errors;
    snapshot.schedule_errors = restore_watchdog_schedule_errors;

    snapshot.schedule_cleanups =
        restore_watchdog_schedule_cleanups;

    snapshot.schedule_cleanup_misses =
        restore_watchdog_schedule_cleanup_misses;

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    snapshot.fault_schedule_pending =
        restore_fault_schedule_pending;

    snapshot.fault_schedule_injections =
        restore_fault_schedule_injections;

    snapshot.fault_schedule_last_result =
        restore_fault_schedule_last_result;

    snapshot.fault_heartbeat_pending =
        restore_fault_heartbeat_pending;

    snapshot.fault_heartbeat_callback_injections =
        restore_fault_heartbeat_callback_injections;

    snapshot.fault_heartbeat_foreground_injections =
        restore_fault_heartbeat_foreground_injections;

    snapshot.fault_heartbeat_skipped =
        restore_fault_heartbeat_skipped;

    snapshot.fault_heartbeat_original_age =
        restore_fault_heartbeat_original_age;

    snapshot.fault_heartbeat_injected_age =
        restore_fault_heartbeat_injected_age;

    snapshot.fault_heartbeat_check_age =
        restore_fault_heartbeat_check_age;
#endif

    snapshot.stack_valid = restore_watchdog_stack_valid;
    snapshot.stack_size = restore_watchdog_stack_size;
    snapshot.stack_used = restore_watchdog_stack_used;
    snapshot.stack_samples = restore_watchdog_stack_samples;
    snapshot.stack_errors = restore_watchdog_stack_errors;

    snapshot.terminal_stack_samples = restore_watchdog_terminal_stack_samples;
    snapshot.terminal_stack_errors = restore_watchdog_terminal_stack_errors;

    leave_critical_section(flags);

    return snapshot;
}

static const char *restore_watchdog_health_reason(
    const RestoreWatchdogSnapshot &snapshot,
    hrt_abstime now)
{
    if (snapshot.schedule_fault) {
        return "Watchdog scheduling failure";
    }

    if (snapshot.mutex_fault) {
        return "Watchdog mutex failure";
    }

    if (snapshot.timing_fault) {
        return "Watchdog timing failure";
    }

    if (!snapshot.running) {
        return "Watchdog not running";
    }

    if (!snapshot.seen_callback) {
        return "Watchdog awaiting first callback";
    }

    if (!snapshot.seen_check) {
        return "Watchdog awaiting first expiration check";
    }

    if (now < snapshot.heartbeat ||
        now < snapshot.last_check) {

        return "Invalid watchdog timestamp";
    }

    if ((now - snapshot.heartbeat) >=
        RESTORE_WATCHDOG_STALE_US) {

        return "Watchdog heartbeat stale";
    }

    if ((now - snapshot.last_check) >=
        RESTORE_WATCHDOG_STALE_US) {

        return "Watchdog expiration check stale";
    }

    return nullptr;
}

// Caller must hold restore_mutex.
//
// Start the persistent watchdog once per firmware boot.
// Do not restart a failed watchdog automatically.

static int restore_watchdog_start()
{
    const RestoreWatchdogSnapshot snapshot =
        restore_watchdog_snapshot();

    if (snapshot.schedule_fault ||
        snapshot.mutex_fault ||
        snapshot.timing_fault) {

        printf("WATCHDOG_START_REJECTED: Latched failure\n");
        return 1;
    }

    if (snapshot.running) {
        printf("WATCHDOG_ALREADY_STARTED\n");
        return 0;
    }

    if (restore_state != RestoreState::Idle) {
        printf("WATCHDOG_START_REJECTED: Active session\n");
        return 1;
    }

    const hrt_abstime started_at =
        hrt_absolute_time();

    irqstate_t flags = enter_critical_section();

    restore_watchdog_started_at = started_at;
    restore_watchdog_running = true;

    leave_critical_section(flags);

    const int ret = work_queue(
        LPWORK,
        &restore_watchdog_work,
        restore_watchdog_callback,
        nullptr,
        MSEC2TICK(RESTORE_WATCHDOG_INTERVAL_MS));

    if (ret != 0) {

        flags = enter_critical_section();

        restore_watchdog_running = false;
        restore_watchdog_schedule_errors++;
        restore_watchdog_schedule_fault = true;

        leave_critical_section(flags);

        printf("WATCHDOG_START_FAILED=%d\n", ret);
        return 1;
    }

    printf("WATCHDOG_STARTED\n");
#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    printf("WARNING: BENCH-ONLY FAULT-INJECTION FIRMWARE\n");
    printf("FAULT_INJECTION_ENABLED=1\n");
#endif

    printf("WATCHDOG_INTERVAL_MS=%u\n",
           RESTORE_WATCHDOG_INTERVAL_MS);

    printf("WRITE_ENABLED=0\n");

    return 0;
}

// Caller must hold restore_mutex.
//
// Invalidate any active session when watchdog health
// cannot be established.

// Capture a consistent watchdog timestamp and
// latch any detected timing failure.

static const char *restore_watchdog_check_health(
    hrt_abstime &checked_at)
{
    irqstate_t flags = enter_critical_section();

    checked_at = hrt_absolute_time();

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    restore_fault_consume_heartbeat_locked(
        RestoreHeartbeatInjection::Foreground,
        checked_at);
#endif

    if (restore_watchdog_timing_invalid_locked(
            checked_at)) {

        restore_watchdog_timing_fault = true;
    }

    const RestoreWatchdogSnapshot snapshot =
        restore_watchdog_snapshot();

    leave_critical_section(flags);

    return restore_watchdog_health_reason(
        snapshot, checked_at);
}

static const char *restore_watchdog_enforce_health(
    hrt_abstime &checked_at)
{
    const char *reason =
        restore_watchdog_check_health(checked_at);

    if (reason != nullptr &&
        restore_state != RestoreState::Idle) {

        restore_reset();

        restore_health_invalidations++;
        restore_last_expiration_reason = reason;
    }

    return reason;
}

static const char *restore_watchdog_enforce_health()
{
    hrt_abstime checked_at = 0;

    return restore_watchdog_enforce_health(
        checked_at);
}

// Caller must hold restore_mutex.
//
// Use one accepted timestamp for watchdog health,
// session deadline validation and activity refresh.

static const char *restore_command_guard(
    hrt_abstime &accepted_at)
{
    const char *reason =
        restore_watchdog_enforce_health(
            accepted_at);

    if (reason != nullptr) {
        return reason;
    }

    reason = restore_expire_if_needed(
        accepted_at);

    if (reason != nullptr) {

        restore_command_expirations++;
        restore_last_expiration_reason = reason;

        return reason;
    }

    return nullptr;
}

// Caller must hold restore_mutex.
//
// Invalidate an active session following an
// infrastructure failure.

static void restore_invalidate_infrastructure_locked(
    const char *reason)
{
    if (restore_state != RestoreState::Idle) {

        restore_reset();

        restore_infrastructure_invalidations++;
        restore_last_expiration_reason = reason;
    }
}

// Use from command dispatch when restore_mutex
// is not already held.

static void restore_invalidate_infrastructure(
    const char *reason)
{
    RestoreLock lock;

    if (!lock.locked()) {
        PX4_ERR("FRAM RESTORE: Mutex acquisition failed");
        return;
    }

    restore_invalidate_infrastructure_locked(reason);
}

// Return elapsed milliseconds without unsigned underflow.

static uint64_t restore_age_ms(
    hrt_abstime now,
    hrt_abstime timestamp)
{
    if (now < timestamp) {
        return 0;
    }

    return (uint64_t)((now - timestamp) / 1000ULL);
}

// Caller must hold restore_mutex.
//
// Report watchdog health and persistent diagnostics.

static void restore_watchdog_print_status()
{
    const RestoreWatchdogSnapshot snapshot =
        restore_watchdog_snapshot();

    const hrt_abstime now = hrt_absolute_time();

    const char *reason =
        restore_watchdog_health_reason(snapshot, now);

    printf("WATCHDOG_RUNNING=%u\n",
           snapshot.running ? 1U : 0U);

    printf("WATCHDOG_HEALTHY=%u\n",
           reason == nullptr ? 1U : 0U);

    printf("WATCHDOG_HEALTH_REASON=%s\n",
           reason == nullptr ? "NONE" : reason);

    printf("WATCHDOG_MUTEX_FAULT=%u\n",
           snapshot.mutex_fault ? 1U : 0U);

    printf("WATCHDOG_SCHEDULE_FAULT=%u\n",
           snapshot.schedule_fault ? 1U : 0U);

    printf("WATCHDOG_TIMING_FAULT=%u\n",
           snapshot.timing_fault ? 1U : 0U);

    printf("WATCHDOG_INTERVAL_MS=%u\n",
           RESTORE_WATCHDOG_INTERVAL_MS);

    printf("WATCHDOG_STALE_MS=%" PRIu64 "\n",
           (uint64_t)(RESTORE_WATCHDOG_STALE_US / 1000ULL));

    printf("WATCHDOG_SEEN_CALLBACK=%u\n",
           snapshot.seen_callback ? 1U : 0U);

    printf("WATCHDOG_SEEN_CHECK=%u\n",
           snapshot.seen_check ? 1U : 0U);

    printf("WATCHDOG_HEARTBEAT_AGE_MS=%" PRIu64 "\n",
           snapshot.seen_callback ?
           restore_age_ms(now, snapshot.heartbeat) :
           (uint64_t)0);

    printf("WATCHDOG_CHECK_AGE_MS=%" PRIu64 "\n",
           snapshot.seen_check ?
           restore_age_ms(now, snapshot.last_check) :
           (uint64_t)0);

    printf("WATCHDOG_CALLBACKS=%" PRIu32 "\n",
           snapshot.callbacks);

    printf("WATCHDOG_CHECKS=%" PRIu32 "\n",
           snapshot.checks);

    printf("WATCHDOG_LOCK_MISSES=%" PRIu32 "\n",
           snapshot.lock_misses);

    printf("WATCHDOG_MUTEX_ERRORS=%" PRIu32 "\n",
           snapshot.mutex_errors);

    printf("WATCHDOG_SCHEDULE_ERRORS=%" PRIu32 "\n",
           snapshot.schedule_errors);

    printf("WATCHDOG_SCHEDULE_CLEANUPS=%" PRIu32 "\n",
           snapshot.schedule_cleanups);

    printf("WATCHDOG_SCHEDULE_CLEANUP_MISSES=%" PRIu32 "\n",
           snapshot.schedule_cleanup_misses);

    const uint32_t stack_free =
        snapshot.stack_used <= snapshot.stack_size ?
        snapshot.stack_size - snapshot.stack_used : 0;

    const uint32_t stack_percent =
        snapshot.stack_size != 0 ?
        (uint32_t)(((uint64_t)snapshot.stack_used * 100ULL +
                snapshot.stack_size - 1ULL) /
                snapshot.stack_size) : 0;

    printf("WATCHDOG_STACK_VALID=%u\n",
        snapshot.stack_valid ? 1U : 0U);

    printf("WATCHDOG_STACK_SIZE_BYTES=%" PRIu32 "\n",
        snapshot.stack_size);

    printf("WATCHDOG_STACK_USED_BYTES=%" PRIu32 "\n",
        snapshot.stack_used);

    printf("WATCHDOG_STACK_FREE_BYTES=%" PRIu32 "\n",
        stack_free);

    printf("WATCHDOG_STACK_PEAK_PERCENT=%" PRIu32 "\n",
        stack_percent);

    printf("WATCHDOG_STACK_SAMPLES=%" PRIu32 "\n",
        snapshot.stack_samples);

    printf("WATCHDOG_STACK_ERRORS=%" PRIu32 "\n",
        snapshot.stack_errors);

    printf("WATCHDOG_TERMINAL_STACK_SAMPLES=%" PRIu32 "\n",
           snapshot.terminal_stack_samples);

    printf("WATCHDOG_TERMINAL_STACK_ERRORS=%" PRIu32 "\n",
           snapshot.terminal_stack_errors);

    printf("WATCHDOG_EXPIRATIONS=%" PRIu32 "\n",
           restore_watchdog_expirations);

    printf("COMMAND_EXPIRATIONS=%" PRIu32 "\n",
           restore_command_expirations);

    printf("HEALTH_INVALIDATIONS=%" PRIu32 "\n",
           restore_health_invalidations);

    printf("INFRASTRUCTURE_INVALIDATIONS=%" PRIu32 "\n",
           restore_infrastructure_invalidations);

    printf("LAST_EXPIRATION_REASON=%s\n",
           restore_last_expiration_reason);
}

static const char *restore_state_name()
{
    switch (restore_state) {
    case RestoreState::Idle:
        return "IDLE";

    case RestoreState::Receiving:
        return "RECEIVING";

    case RestoreState::Validated:
        return "VALIDATED";
    }

    return "UNKNOWN";
}

static bool restore_geometry_valid(
    const mtd_instance_s &instance)
{
    struct mtd_dev_s *dev = instance.mtd_dev;

    if (instance.raw_isolated != 1 ||
        instance.config_result != 0 ||
        instance.n_partitions_current != 0 ||
        dev == nullptr ||
        dev->ioctl == nullptr) {

        return false;
    }

    struct mtd_geometry_s geo {};

    int ret = dev->ioctl(
        dev,
        MTDIOC_GEOMETRY,
        (unsigned long)((uintptr_t)&geo));

    if (ret != 0 ||
        geo.blocksize != RESTORE_BLOCK_SIZE ||
        geo.erasesize != RESTORE_BLOCK_SIZE ||
        geo.neraseblocks != RESTORE_BLOCK_COUNT) {

        return false;
    }

    struct partition_info_s info {};

    ret = dev->ioctl(
        dev,
        BIOC_PARTINFO,
        (unsigned long)((uintptr_t)&info));

    return ret == 0 &&
           info.sectorsize == RESTORE_BLOCK_SIZE &&
           info.numsectors == RESTORE_BLOCK_COUNT &&
           info.startsector == 0;
}

static int restore_hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}

static bool restore_parse_index(
    const char *text,
    unsigned &index)
{
    if (text == nullptr || *text == '\0' ||
        strlen(text) > 4) {
        return false;
    }

    unsigned value = 0;

    while (*text != '\0') {

        if (*text < '0' || *text > '9') {
            return false;
        }

        value = value * 10 + (*text - '0');

        if (value >= RESTORE_BLOCK_COUNT) {
            return false;
        }

        text++;
    }

    index = value;
    return true;
}

static bool restore_token_valid(const char *token)
{
    if (token == nullptr ||
        strlen(token) != RESTORE_TOKEN_LENGTH) {

        return false;
    }

    for (unsigned i = 0;
         i < RESTORE_TOKEN_LENGTH; i++) {

        const char c = token[i];

        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'f'))) {

            return false;
        }
    }

    return true;
}

static bool restore_token_matches(const char *token)
{
    return restore_state != RestoreState::Idle &&
           restore_token_valid(token) &&
           strcmp(token, restore_token) == 0;
}

static int restore_reject(const char *reason)
{
    printf("RESTORE_REJECTED: %s\n", reason);

    printf("RESTORE_STATE=%s\n",
           restore_state_name());

    printf("WRITE_ENABLED=0\n");

    return 1;
}

static int restore_fail(const char *reason)
{
    restore_reset();

    printf("RESTORE_ERROR: %s\n", reason);
    printf("RESTORE_STATE=IDLE\n");
    printf("WRITE_ENABLED=0\n");

    return 1;
}

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)

static int mtd_fault(
    const mtd_instance_s &instance,
    int argc,
    char *argv[])
{
    if (argc < 1) {
        PX4_ERR("Missing fault subcommand");
        return 1;
    }

    const bool is_status =
        strcmp(argv[0], "status") == 0;

    const bool is_hold =
        strcmp(argv[0], "hold") == 0;

    const bool is_schedule =
        strcmp(argv[0], "schedule") == 0;

    const bool is_heartbeat =
        strcmp(argv[0], "heartbeat") == 0;

    RestoreHeartbeatInjection heartbeat_mode =
        RestoreHeartbeatInjection::None;

    unsigned hold_ms = 0;
    bool schedule_hold = false;

    if (is_status) {

        if (argc != 1) {
            PX4_ERR("Invalid fault status arguments");
            return 1;
        }

    } else if (is_hold) {

        if (argc != 2) {
            PX4_ERR("Usage: mtd fault hold 750|2500");
            return 1;
        }

        if (strcmp(argv[1], "750") == 0) {
            hold_ms = 750;

        } else if (strcmp(argv[1], "2500") == 0) {
            hold_ms = 2500;

        } else {
            PX4_ERR("Unsupported fault hold duration");
            return 1;
        }

    } else if (is_schedule) {

        if (argc == 2 &&
            strcmp(argv[1], "once") == 0) {

            // Schedule failure without intentional mutex hold.

        } else if (argc == 3 &&
                   strcmp(argv[1], "hold") == 0 &&
                   strcmp(argv[2], "750") == 0) {

            schedule_hold = true;
            hold_ms = 750;

        } else {

            PX4_ERR("Usage: mtd fault schedule once|hold 750");
            return 1;
        }

    } else if (is_heartbeat) {

        if (argc != 2) {
            PX4_ERR("Usage: mtd fault heartbeat callback|foreground");
            return 1;
        }

        if (strcmp(argv[1], "callback") == 0) {

            heartbeat_mode =
                RestoreHeartbeatInjection::Callback;

        } else if (strcmp(argv[1], "foreground") == 0) {

            heartbeat_mode =
                RestoreHeartbeatInjection::Foreground;

        } else {

            PX4_ERR("Unsupported heartbeat injection mode");
            return 1;
        }

    } else {
        PX4_ERR("Unsupported fault subcommand");
        return 1;
    }

    hrt_abstime started_at = 0;
    hrt_abstime finished_at = 0;

    RestoreWatchdogSnapshot before {};
    RestoreWatchdogSnapshot after {};
    uint32_t health_invalidations_before = 0;
    uint32_t health_invalidations_after = 0;

    {
        RestoreLock lock;

        if (!lock.locked()) {
            PX4_ERR("FRAM FAULT: Mutex acquisition failed");
            return 1;
        }

        if (!restore_geometry_valid(instance)) {

            restore_invalidate_infrastructure_locked(
                "Invalid raw geometry");

            PX4_ERR("FRAM FAULT: Invalid raw geometry");
            return 1;
        }

        if (is_status) {

            const RestoreWatchdogSnapshot snapshot =
                restore_watchdog_snapshot();

            printf("FAULT_INJECTION_ENABLED=1\n");
            printf("FAULT_HOLD_SHORT_MS=750\n");
            printf("FAULT_HOLD_LONG_MS=2500\n");

            printf("FAULT_SCHEDULE_PENDING=%u\n",
                   snapshot.fault_schedule_pending ? 1U : 0U);

            printf("FAULT_SCHEDULE_INJECTIONS=%" PRIu32 "\n",
                   snapshot.fault_schedule_injections);

            printf("FAULT_SCHEDULE_LAST_RESULT=%d\n",
                   snapshot.fault_schedule_last_result);

            const char *heartbeat_pending = "UNKNOWN";

            switch (snapshot.fault_heartbeat_pending) {
            case RestoreHeartbeatInjection::None:
                heartbeat_pending = "NONE";
                break;

            case RestoreHeartbeatInjection::Callback:
                heartbeat_pending = "CALLBACK";
                break;

            case RestoreHeartbeatInjection::Foreground:
                heartbeat_pending = "FOREGROUND";
                break;
            }

            printf("FAULT_HEARTBEAT_PENDING=%s\n",
                   heartbeat_pending);

            printf("FAULT_HEARTBEAT_CALLBACK_INJECTIONS=%" PRIu32 "\n",
                   snapshot.fault_heartbeat_callback_injections);

            printf("FAULT_HEARTBEAT_FOREGROUND_INJECTIONS=%" PRIu32 "\n",
                   snapshot.fault_heartbeat_foreground_injections);

            printf("FAULT_HEARTBEAT_SKIPPED=%" PRIu32 "\n",
                   snapshot.fault_heartbeat_skipped);

            printf("FAULT_HEARTBEAT_ORIGINAL_AGE_MS=%" PRIu64 "\n",
                   (uint64_t)(snapshot.fault_heartbeat_original_age /
                              1000ULL));

            printf("FAULT_HEARTBEAT_INJECTED_AGE_MS=%" PRIu64 "\n",
                   (uint64_t)(snapshot.fault_heartbeat_injected_age /
                              1000ULL));

            printf("FAULT_HEARTBEAT_CHECK_AGE_MS=%" PRIu64 "\n",
                   (uint64_t)(snapshot.fault_heartbeat_check_age /
                              1000ULL));

            // Observe session state without invoking
            // expiration or watchdog health enforcement.

            printf("FAULT_OBSERVED_STATE=%s\n",
                   restore_state_name());

            printf("FAULT_OBSERVED_BLOCKS=%u\n",
                   restore_received);

            printf("FAULT_OBSERVED_CRC32=%08" PRIx32 "\n",
                   restore_crc);

            printf("FAULT_OBSERVED_SESSION_ACTIVE=%u\n",
                   restore_state != RestoreState::Idle ? 1U : 0U);

            printf("WRITE_ENABLED=0\n");

            restore_watchdog_print_status();

            return 0;
        }

        const char *reason =
            restore_watchdog_enforce_health();

        if (reason != nullptr) {
            printf("FAULT_REJECTED: %s\n", reason);
            return 1;
        }

        before = restore_watchdog_snapshot();
        health_invalidations_before =
            restore_health_invalidations;

        if (is_heartbeat) {

            irqstate_t flags = enter_critical_section();

            const hrt_abstime now =
                hrt_absolute_time();

            const bool unavailable =
                !restore_watchdog_running ||
                !restore_watchdog_seen_callback ||
                !restore_watchdog_seen_check ||
                restore_watchdog_schedule_fault ||
                restore_watchdog_mutex_fault ||
                restore_watchdog_timing_fault ||
                restore_watchdog_timing_invalid_locked(now);

            const bool insufficient_uptime =
                now < RESTORE_FAULT_HEARTBEAT_AGE_US;

            const bool already_pending =
                restore_fault_schedule_pending ||
                restore_fault_heartbeat_pending !=
                    RestoreHeartbeatInjection::None;

            if (!unavailable &&
                !insufficient_uptime &&
                !already_pending) {

                restore_fault_heartbeat_pending =
                    heartbeat_mode;
            }

            leave_critical_section(flags);

            if (unavailable) {
                printf("FAULT_REJECTED: Watchdog unavailable\n");
                return 1;
            }

            if (insufficient_uptime) {
                printf("FAULT_REJECTED: Insufficient HRT uptime\n");
                return 1;
            }

            if (already_pending) {
                printf("FAULT_REJECTED: Injection already pending\n");
                return 1;
            }

            if (heartbeat_mode ==
                RestoreHeartbeatInjection::Callback) {

                printf("FAULT_HEARTBEAT_REQUESTED=CALLBACK\n");
                printf("WRITE_ENABLED=0\n");

                return 0;
            }

            // Retain the restore mutex and exercise the
            // existing foreground health enforcement path.

            const char *heartbeat_reason =
                restore_watchdog_enforce_health();

            const RestoreWatchdogSnapshot result =
                restore_watchdog_snapshot();

            const bool injected =
                result.fault_heartbeat_foreground_injections -
                before.fault_heartbeat_foreground_injections == 1U;

            printf("FAULT_HEARTBEAT_REQUESTED=FOREGROUND\n");

            printf("FAULT_HEARTBEAT_INJECTED=%u\n",
                   injected ? 1U : 0U);

            printf("FAULT_HEARTBEAT_TIMING_LATCHED=%u\n",
                   result.timing_fault ? 1U : 0U);

            printf("FAULT_HEARTBEAT_HEALTH_REASON=%s\n",
                   heartbeat_reason == nullptr ?
                   "NONE" : heartbeat_reason);

            printf("FAULT_HEALTH_INVALIDATION_DELTA=%" PRIu32 "\n",
                   restore_health_invalidations -
                   health_invalidations_before);

            printf("WRITE_ENABLED=0\n");

            return injected &&
                   result.timing_fault &&
                   heartbeat_reason != nullptr ? 0 : 1;
        }

        if (is_schedule) {

            irqstate_t flags = enter_critical_section();

            const bool unavailable =
                !restore_watchdog_running ||
                restore_watchdog_schedule_fault ||
                restore_watchdog_mutex_fault ||
                restore_watchdog_timing_fault;

            const bool already_pending =
                restore_fault_schedule_pending ||
                restore_fault_heartbeat_pending !=
                    RestoreHeartbeatInjection::None;

            if (!unavailable && !already_pending) {
                restore_fault_schedule_pending = true;
            }

            leave_critical_section(flags);

            if (unavailable) {
                printf("FAULT_REJECTED: Watchdog unavailable\n");
                return 1;
            }

            if (already_pending) {
                printf("FAULT_REJECTED: Injection already pending\n");
                return 1;
            }

            printf("FAULT_SCHEDULE_REQUESTED\n");
            printf("WRITE_ENABLED=0\n");

            if (!schedule_hold) {
                return 0;
            }

        }

        printf("FAULT_HOLD_BEGIN_MS=%u\n", hold_ms);

        started_at = hrt_absolute_time();

        const hrt_abstime duration_us =
            (hrt_abstime)hold_ms * 1000ULL;

        // Sleep while retaining the real restore mutex.
        // No critical section is held during this delay.

        while (true) {

            const hrt_abstime now =
                hrt_absolute_time();

            if (now < started_at) {
                PX4_ERR("FRAM FAULT: Invalid timestamp");
                return 1;
            }

            const hrt_abstime elapsed =
                now - started_at;

            if (elapsed >= duration_us) {
                break;
            }

            const hrt_abstime remaining =
                duration_us - elapsed;

            const useconds_t sleep_us =
                (useconds_t)(remaining > 100000ULL ?
                             100000ULL : remaining);

            if (usleep(sleep_us) != 0 &&
                errno != EINTR) {

                PX4_ERR("FRAM FAULT: Sleep failed");
                return 1;
            }
        }

        finished_at = hrt_absolute_time();

        after = restore_watchdog_snapshot();
        health_invalidations_after =
            restore_health_invalidations;

    } // RestoreLock releases the mutex here.

    printf("FAULT_HOLD_COMPLETE\n");

    printf("FAULT_HOLD_REQUESTED_MS=%u\n",
           hold_ms);

    printf("FAULT_HOLD_ELAPSED_US=%" PRIu64 "\n",
           (uint64_t)(finished_at - started_at));

    printf("FAULT_CALLBACK_DELTA=%" PRIu32 "\n",
           after.callbacks - before.callbacks);

    printf("FAULT_CHECK_DELTA=%" PRIu32 "\n",
           after.checks - before.checks);

    printf("FAULT_LOCK_MISS_DELTA=%" PRIu32 "\n",
           after.lock_misses - before.lock_misses);

    printf("FAULT_TIMING_LATCHED=%u\n",
           after.timing_fault ? 1U : 0U);

    if (schedule_hold) {

        printf("FAULT_SCHEDULE_INJECTION_DELTA=%" PRIu32 "\n",
               after.fault_schedule_injections -
               before.fault_schedule_injections);

        printf("FAULT_SCHEDULE_ERROR_DELTA=%" PRIu32 "\n",
               after.schedule_errors -
               before.schedule_errors);

        printf("FAULT_SCHEDULE_CLEANUP_DELTA=%" PRIu32 "\n",
               after.schedule_cleanups -
               before.schedule_cleanups);

        printf("FAULT_SCHEDULE_CLEANUP_MISS_DELTA=%" PRIu32 "\n",
               after.schedule_cleanup_misses -
               before.schedule_cleanup_misses);

        printf("FAULT_HEALTH_INVALIDATION_DELTA=%" PRIu32 "\n",
               health_invalidations_after -
               health_invalidations_before);

        printf("FAULT_TERMINAL_STACK_SAMPLE_DELTA=%" PRIu32 "\n",
               after.terminal_stack_samples -
               before.terminal_stack_samples);

        printf("FAULT_TERMINAL_STACK_ERROR_DELTA=%" PRIu32 "\n",
               after.terminal_stack_errors -
               before.terminal_stack_errors);

        printf("FAULT_SCHEDULE_LATCHED=%u\n",
               after.schedule_fault ? 1U : 0U);

        printf("FAULT_SCHEDULE_PENDING_AFTER=%u\n",
               after.fault_schedule_pending ? 1U : 0U);

        printf("FAULT_SCHEDULE_RESULT=%d\n",
               after.fault_schedule_last_result);
    }

    printf("WRITE_ENABLED=0\n");

    return 0;

}

#endif // PX4_DIAG_FRAM_FAULT_INJECTION

static int mtd_restore(
    const mtd_instance_s &instance,
    int argc,
    char *argv[])
{
    RestoreLock lock;

    if (!lock.locked()) {
        PX4_ERR("FRAM RESTORE: Mutex acquisition failed");
        return 1;
    }

    const char *expired =
        restore_expire_if_needed(hrt_absolute_time());

    if (expired != nullptr) {
        restore_command_expirations++;
        restore_last_expiration_reason = expired;

        printf("RESTORE_EXPIRED: %s\n", expired);
    }

    const char *watchdog_error =
        restore_watchdog_enforce_health();

    if (argc < 1) {
        return restore_reject("Missing subcommand");
    }

    const char *cmd = argv[0];

    const bool is_begin = strcmp(cmd, "begin") == 0;
    const bool is_status = strcmp(cmd, "status") == 0;

    // Status remains available even when the
    // watchdog is unhealthy.

    if (!is_status && watchdog_error != nullptr) {
        return restore_reject(watchdog_error);
    }

    // All other commands require ownership.
    if (!is_begin && !is_status) {

        if (argc < 2) {
            return restore_reject("Missing session token");
        }

        if (!restore_token_matches(argv[1])) {
            return restore_reject("Invalid session token");
        }
    }

    if (!restore_geometry_valid(instance)) {

        restore_invalidate_infrastructure_locked(
            "Invalid raw geometry");

        return restore_reject("Invalid raw geometry");
    }

    if (!strcmp(cmd, "begin")) {

        if (argc != 2) {
            return restore_reject("Invalid begin arguments");
        }

        if (!restore_token_valid(argv[1])) {
            return restore_reject("Invalid session token");
        }

        if (restore_state != RestoreState::Idle) {
            return restore_reject("Session already active");
        }

        restore_reset();

        hrt_abstime accepted_at = 0;

        const char *guard_error =
            restore_command_guard(accepted_at);

        if (guard_error != nullptr) {
            return restore_reject(guard_error);
        }

        memcpy(restore_token,
               argv[1],
               RESTORE_TOKEN_LENGTH + 1);

        restore_started_at = accepted_at;
        restore_last_activity_at = accepted_at;

	restore_state = RestoreState::Receiving;

	printf("RESTORE_BEGIN\n");
        printf("BLOCK_SIZE=%u\n", RESTORE_BLOCK_SIZE);
        printf("BLOCK_COUNT=%u\n", RESTORE_BLOCK_COUNT);
        printf("CAPACITY=%u\n", RESTORE_CAPACITY);
        printf("WRITE_ENABLED=0\n");

        return 0;
    }

    if (!strcmp(cmd, "abort")) {

        if (argc != 2) {
            return restore_fail("Invalid abort arguments");
        }

        restore_reset();

        printf("RESTORE_ABORTED\n");
        printf("RESTORE_STATE=IDLE\n");
        printf("WRITE_ENABLED=0\n");

        return 0;
    }

    if (!strcmp(cmd, "status")) {

        if (argc != 1) {
            return restore_reject("Invalid status arguments");
        }

        printf("RESTORE_STATE=%s\n",
               restore_state_name());

        printf("BLOCKS_RECEIVED=%u\n",
               restore_received);

        printf("BLOCKS_REQUIRED=%u\n",
               RESTORE_BLOCK_COUNT);

        printf("CRC32=%08lx\n",
               (unsigned long)restore_crc);

	printf("SESSION_ACTIVE=%u\n",
	       restore_state != RestoreState::Idle ? 1U : 0U);

	const hrt_abstime now = hrt_absolute_time();

	const bool active =
	    restore_state != RestoreState::Idle;

        printf("SESSION_AGE_MS=%" PRIu64 "\n",
               active ?
               restore_age_ms(now, restore_started_at) :
               (uint64_t)0);

        printf("SESSION_IDLE_MS=%" PRIu64 "\n",
               active ?
               restore_age_ms(now, restore_last_activity_at) :
               (uint64_t)0);

	printf("IDLE_TIMEOUT_MS=%" PRIu64 "\n",
	       (uint64_t)(RESTORE_IDLE_TIMEOUT_US / 1000ULL));

        printf("MAX_LIFETIME_MS=%" PRIu64 "\n",
               (uint64_t)(RESTORE_MAX_LIFETIME_US / 1000ULL));

        restore_watchdog_print_status();

        printf("WRITE_ENABLED=0\n");

        return 0;
    }

    if (!strcmp(cmd, "block")) {

        if (argc != 4) {
            return restore_fail("Invalid block arguments");
        }

        if (restore_state != RestoreState::Receiving) {
            return restore_fail("Not receiving");
        }

        unsigned index;

        if (!restore_parse_index(argv[2], index)) {
            return restore_fail("Invalid block index");
        }

        if (strlen(argv[3]) != RESTORE_BLOCK_SIZE * 2) {
            return restore_fail("Invalid block length");
        }

        unsigned byte_index = index / 8;
        uint8_t mask = (uint8_t)(1U << (index % 8));

        if (restore_bitmap[byte_index] & mask) {
            return restore_fail("Duplicate block");
        }

        uint8_t data[RESTORE_BLOCK_SIZE];

        for (unsigned i = 0; i < RESTORE_BLOCK_SIZE; i++) {

            int high = restore_hex_digit(argv[3][i * 2]);
            int low = restore_hex_digit(argv[3][i * 2 + 1]);

            if (high < 0 || low < 0) {
                return restore_fail("Invalid hexadecimal");
            }

            data[i] = (uint8_t)((high << 4) | low);
        }

        hrt_abstime accepted_at = 0;

        const char *guard_error =
            restore_command_guard(accepted_at);

        if (guard_error != nullptr) {
            return restore_reject(guard_error);
        }

        memcpy(&restore_image[index * RESTORE_BLOCK_SIZE],
               data, RESTORE_BLOCK_SIZE);

	restore_bitmap[byte_index] |= mask;
	restore_received++;

        restore_last_activity_at = accepted_at;

	printf("RESTORE_ACK=%04u\n", index);

        return 0;
    }

    if (!strcmp(cmd, "validate")) {

        if (argc != 2) {
            return restore_fail("Invalid validate arguments");
        }

        if (restore_state != RestoreState::Receiving) {
            return restore_fail("Not receiving");
        }

        if (restore_received != RESTORE_BLOCK_COUNT) {
            return restore_fail("Incomplete image");
        }

        for (unsigned i = 0;
             i < sizeof(restore_bitmap); i++) {

            if (restore_bitmap[i] != 0xFF) {
                return restore_fail("Missing blocks");
            }
        }

        restore_crc = crc32part(
            restore_image,
            RESTORE_CAPACITY,
            0);

        hrt_abstime accepted_at = 0;

        const char *guard_error =
            restore_command_guard(accepted_at);

        if (guard_error != nullptr) {
            return restore_reject(guard_error);
        }

        if (restore_crc != RESTORE_EXPECTED_CRC) {

            printf("RECEIVED_CRC32=%08lx\n",
                   (unsigned long)restore_crc);

            return restore_fail("CRC32 mismatch");
        }

        restore_last_activity_at = accepted_at;

	restore_state = RestoreState::Validated;

	printf("RESTORE_VALIDATED\n");
        printf("CAPACITY=%u\n", RESTORE_CAPACITY);
        printf("CRC32=%08lx\n",
               (unsigned long)restore_crc);

        printf("WRITE_ENABLED=0\n");

        return 0;
    }

    return restore_fail("Unsupported subcommand");
}

#endif // PX4_DIAG_FRAM_WRITETEST

static int mtd_stats(const mtd_instance_s &instance)
{
    struct mtd_dev_s *dev = instance.mtd_dev;

    if (dev == nullptr || dev->ioctl == nullptr) {
        PX4_ERR("MTD device unavailable");
        return 1;
    }

    struct ramtron_stats_s stats {};

    int ret = dev->ioctl(
        dev,
        MTDIOC_RAMTRON_STATS,
        (unsigned long)((uintptr_t)&stats));

    if (ret != 0) {
        PX4_ERR("RAMTRON stats failed: %d", ret);
        return 1;
    }

    printf("\nRAMTRON Driver Statistics\n");
    printf("-------------------------\n");

    printf("Block reads:\n");
    printf("  Calls:           %" PRIu32 "\n",
           stats.bread_calls);
    printf("  Blocks:          %" PRIu32 "\n",
           stats.bread_blocks);

    printf("\nBlock writes:\n");
    printf("  Calls:           %" PRIu32 "\n",
           stats.bwrite_calls);
    printf("  Blocks:          %" PRIu32 "\n",
           stats.bwrite_blocks);
    printf("  Single calls:    %" PRIu32 "\n",
           stats.bwrite_single_calls);
    printf("  Multi calls:     %" PRIu32 "\n",
           stats.bwrite_multi_calls);
    printf("  Maximum blocks:  %" PRIu32 "\n",
           stats.bwrite_max_blocks);

    printf("\nByte reads (includes block reads):\n");
    printf("  Calls:           %" PRIu32 "\n",
           stats.read_calls);
    printf("  Bytes:           %" PRIu32 "\n",
           stats.read_bytes);

    printf("\nLogical erases:\n");
    printf("  Calls:           %" PRIu32 "\n",
           stats.erase_calls);
    printf("  Blocks:          %" PRIu32 "\n",
           stats.erase_blocks);

    printf("\n");

    return 0;
}

static void print_usage()
{
#if !defined(CONSTRAINED_FLASH)

        PRINT_MODULE_DESCRIPTION("Utility to mount and test partitions (based on FRAM/EEPROM storage as defined by the board)");

        PRINT_MODULE_USAGE_NAME("mtd", "command");
        PRINT_MODULE_USAGE_COMMAND_DESCR("status", "Print status information");
        PRINT_MODULE_USAGE_COMMAND_DESCR("verify", "Perform read-only FRAM verification");
        PRINT_MODULE_USAGE_COMMAND_DESCR("stats", "Print RAMTRON driver statistics");

#if defined(PX4_DIAG_FRAM_WRITETEST)
        PRINT_MODULE_USAGE_COMMAND_DESCR("dump", "Dump raw FRAM image");
        PRINT_MODULE_USAGE_COMMAND_DESCR("restore", "SRAM-only restore staging");
        PRINT_MODULE_USAGE_COMMAND_DESCR("watchdog", "Start restore watchdog");
        PRINT_MODULE_USAGE_PARAM_COMMENT("Watchdog usage: mtd watchdog start");
#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
        PRINT_MODULE_USAGE_COMMAND_DESCR("fault", "Bench-only watchdog fault injection");
        PRINT_MODULE_USAGE_PARAM_COMMENT("Fault usage: mtd fault status | hold 750 | hold 2500 | schedule once | schedule hold 750");
        PRINT_MODULE_USAGE_PARAM_COMMENT("             mtd fault heartbeat callback | heartbeat foreground");
#endif

#endif

        PRINT_MODULE_USAGE_COMMAND_DESCR("readtest", "Perform read test");
        PRINT_MODULE_USAGE_COMMAND_DESCR("rwtest", "Perform read-write test");

        PRINT_MODULE_USAGE_COMMAND_DESCR("erase", "Erase partition(s)");
        PRINT_MODULE_USAGE_PARAM_COMMENT("The commands 'readtest' and 'rwtest' have an optional instance index:");
        PRINT_MODULE_USAGE_PARAM_INT('i', 0, 0, 1, "storage index (if the board has multiple storages)", true);

        PRINT_MODULE_USAGE_PARAM_COMMENT("The commands 'readtest', 'rwtest' and 'erase' have an optional parameter:");
        PRINT_MODULE_USAGE_ARG("<partition_name1> [<partition_name2> ...]",
                               "Partition names (eg. /fs/mtd_params), use system default if not provided", true);
#else

#if defined(PX4_DIAG_FRAM_WRITETEST)

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
    printf("mtd status | verify | stats | dump | restore | watchdog | fault\n");
    printf("Fault usage: mtd fault status | hold 750 | hold 2500 | schedule once | schedule hold 750\n");
    printf("             mtd fault heartbeat callback | heartbeat foreground\n");
#else
    printf("mtd status | verify | stats | dump | restore | watchdog\n");
#endif

    printf("Watchdog usage: mtd watchdog start\n");

#else
    printf("mtd status | verify | stats\n");
#endif

#endif

}

int mtd_erase(mtd_instance_s &instance)
{
	uint8_t v[64];
	memset(v, 0xFF, sizeof(v));

	for (uint8_t i = 0; i < instance.n_partitions_current; i++) {

		uint32_t count = 0;
		printf("Erasing %s\n", instance.partition_names[i]);
		int fd = open(instance.partition_names[i], O_WRONLY);

		if (fd == -1) {
			PX4_ERR("Failed to open partition");
			return 1;
		}

		while (write(fd, v, sizeof(v)) == sizeof(v)) {
			count += sizeof(v);
		}

		printf("Erased %" PRIu32 " bytes\n", count);
		close(fd);
	}

	return 0;
}

#if !defined(CONSTRAINED_FLASH)

/*
  readtest is useful during startup to validate the device is
  responding on the bus. It relies on the driver returning an error on
  bad reads (the ramtron driver does return an error)
 */
int mtd_readtest(const mtd_instance_s &instance)
{
	uint8_t v[128];

	for (uint8_t i = 0; i < instance.n_partitions_current; i++) {
		ssize_t count = 0;

		ssize_t expected_size = px4_mtd_get_partition_size(&instance, instance.partition_names[i]);

		if (expected_size == 0) {
			PX4_ERR("Failed partition size is 0");
			return 1;
		}

		printf("reading %s expecting %zd bytes\n", instance.partition_names[i], expected_size);
		int fd = open(instance.partition_names[i], O_RDONLY);

		if (fd == -1) {
			PX4_ERR("Failed to open partition");
			return 1;
		}

		while (read(fd, v, sizeof(v)) == sizeof(v)) {
			count += sizeof(v);
		}

		if (count != expected_size) {
			PX4_ERR("Failed to read partition - got %zd/%zd bytes", count, expected_size);
			return 1;
		}

		close(fd);
	}

	printf("readtest OK\n");
	return 0;
}

/*
  rwtest is useful during startup to validate the device is
  responding on the bus for both reads and writes. It reads data in
  blocks and writes the data back, then reads it again, failing if the
  data isn't the same
 */
int mtd_rwtest(const mtd_instance_s &instance)
{
	uint8_t v[128], v2[128];

	for (uint8_t i = 0; i < instance.n_partitions_current; i++) {
		ssize_t count = 0;
		off_t offset = 0;

		ssize_t expected_size = px4_mtd_get_partition_size(&instance, instance.partition_names[i]);

		if (expected_size == 0) {
			PX4_ERR("Failed partition size is 0");
			return 1;
		}

		printf("rwtest %s testing %zd bytes\n", instance.partition_names[i], expected_size);

		bool run = true;

		while (run) {

			int fd = open(instance.partition_names[i], O_RDWR);

			if (fd == -1) {
				PX4_ERR("Failed to open partition");
				return 1;
			}

			if (read(fd, v, sizeof(v)) != sizeof(v)) {
				PX4_ERR("read failed");
				close(fd);
				return 1;
			}

			count += sizeof(v);

			if (lseek(fd, offset, SEEK_SET) != offset) {
				PX4_ERR("seek failed");
				close(fd);
				return 1;
			}

			if (write(fd, v, sizeof(v)) != sizeof(v)) {
				PX4_ERR("write failed");
				close(fd);
				return 1;
			}

			//sync and close to discard data from the Block Device buffer
			if (OK != fsync(fd)) {
				PX4_ERR("Failed to fsync");
				close(fd);
				return 1;
			}

			if (OK != close(fd)) {
				PX4_ERR("Failed to close partition");
				return 1;
			}

			fd = open(instance.partition_names[i], O_RDONLY);

			if (fd == -1) {
				PX4_ERR("Failed to open partition");
				return 1;
			}

			if (lseek(fd, offset, SEEK_SET) != offset) {
				PX4_ERR("seek failed");
				close(fd);
				return 1;
			}

			if (read(fd, v2, sizeof(v2)) != sizeof(v2)) {
				PX4_ERR("read failed");
				close(fd);
				return 1;
			}

			if (OK != close(fd)) {
				PX4_ERR("Failed to close partition");
				return 1;
			}

			if (memcmp(v, v2, sizeof(v2)) != 0) {
				PX4_ERR("memcmp failed");
				return 1;
			}

			offset += sizeof(v);

			if (count >= expected_size) {
				run = false;
			}
		}

		if (count != expected_size) {
			PX4_ERR("Failed to read partition - got %zd/%zd bytes", count, expected_size);
			return 1;
		}
	}

	printf("rwtest OK\n");
	return 0;
}

#endif

int mtd_main(int argc, char *argv[])
{
    int myoptind = 1;
    const char *myoptarg = nullptr;
    int ch;
    int instance = 0;

#if defined(PX4_DIAG_FRAM_WRITETEST)

    // Restoration arguments must not be reordered
    // or interpreted as general MTD options.

    const bool direct_restore =
        argc > 1 &&
        strcmp(argv[1], "restore") == 0;

    const bool direct_watchdog =
        argc > 1 &&
        strcmp(argv[1], "watchdog") == 0;

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)

    const bool direct_fault =
        argc > 1 &&
        strcmp(argv[1], "fault") == 0;

    if (!direct_restore &&
        !direct_watchdog &&
        !direct_fault) {

#else

    if (!direct_restore && !direct_watchdog) {

#endif

#endif

        while ((ch = px4_getopt(
                    argc, argv, "i:",
                    &myoptind, &myoptarg)) != EOF) {

            switch (ch) {
            case 'i':
                instance = atoi(myoptarg);
                break;

            default:
                print_usage();
                return -1;
            }
        }

#if defined(PX4_DIAG_FRAM_WRITETEST)

    }

#endif
    if (myoptind < argc) {
        unsigned int num_instances;
        mtd_instance_s **instances =
                px4_mtd_get_instances(&num_instances);

        if (instances == nullptr) {

#if defined(PX4_DIAG_FRAM_WRITETEST)
            restore_invalidate_infrastructure("MTD driver unavailable");
#endif

            PX4_ERR("Driver not running");
            return -1;
        }

#if defined(PX4_DIAG_FRAM_WRITETEST)
        if (num_instances == 0) {
            restore_invalidate_infrastructure(
                "No MTD instances available");
        }
#endif

        if (instance < 0 || (unsigned)instance >= num_instances) {
                PX4_ERR("invalid instance");
                return -1;
        }

        if (instances[instance] == nullptr) {

#if defined(PX4_DIAG_FRAM_WRITETEST)
            if (instance == 0) {
                restore_invalidate_infrastructure(
                    "MTD instance unavailable");
            }
#endif

            PX4_ERR("Invalid MTD instance");
            return 1;
        }

#if defined(PX4_DIAG_FRAM_WRITETEST)

    // Diagnostic command allowlist.
    // Physical FRAM writes remain prohibited.

    const char *cmd = argv[myoptind];

    if (strcmp(cmd, "status") != 0 &&
        strcmp(cmd, "stats") != 0 &&
        strcmp(cmd, "verify") != 0 &&
        strcmp(cmd, "dump") != 0 &&
        strcmp(cmd, "restore") != 0 &&
#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)
        strcmp(cmd, "fault") != 0 &&
#endif
        strcmp(cmd, "watchdog") != 0) {

        PX4_ERR("FRAM DIAG: Command prohibited");
        return 1;
    }

    // Status remains available for troubleshooting
    // even if raw isolation has failed.
    if (strcmp(cmd, "status") != 0) {

        if (instances[instance]->raw_isolated != 1 ||
            instances[instance]->config_result != 0 ||
            instances[instance]->n_partitions_current != 0 ||
            instances[instance]->mtd_dev == nullptr) {

            if (instance == 0) {
                restore_invalidate_infrastructure(
                    "Raw isolation not established");
            }

            PX4_ERR("FRAM DIAG: Raw isolation not established");
            return 1;

        }
    }

#endif

#if !defined(CONSTRAINED_FLASH)

                if (!strcmp(argv[myoptind], "readtest")) {
                        return mtd_readtest(*instances[instance]);
                }

                if (!strcmp(argv[myoptind], "rwtest")) {
                        return mtd_rwtest(*instances[instance]);
                }

#endif

                if (!strcmp(argv[myoptind], "status")) {
                        return mtd_status();
                }

                if (!strcmp(argv[myoptind], "verify")) {
                        return mtd_verify(*instances[instance]);
                }

                if (!strcmp(argv[myoptind], "stats")) {
                        return mtd_stats(*instances[instance]);
                }

#if defined(PX4_DIAG_FRAM_WRITETEST)

#if defined(PX4_DIAG_FRAM_FAULT_INJECTION)

    if (!strcmp(argv[myoptind], "fault")) {

        if (!direct_fault) {
            PX4_ERR("Use mtd fault without options");
            return 1;
        }

        return mtd_fault(
            *instances[instance],
            argc - myoptind - 1,
            &argv[myoptind + 1]);
    }

#endif // PX4_DIAG_FRAM_FAULT_INJECTION

    if (!strcmp(argv[myoptind], "watchdog")) {

        RestoreLock lock;

        if (!lock.locked()) {
            PX4_ERR("FRAM WATCHDOG: Mutex acquisition failed");
            return 1;
        }

        if (!direct_watchdog) {
            PX4_ERR("Use mtd watchdog start without options");
            return 1;
        }

        if (argc - myoptind != 2 ||
            strcmp(argv[myoptind + 1], "start") != 0) {

            PX4_ERR("Usage: mtd watchdog start");
            return 1;
        }

        if (!restore_geometry_valid(*instances[instance])) {

            restore_invalidate_infrastructure_locked(
                "Invalid raw geometry");

            PX4_ERR("FRAM WATCHDOG: Invalid raw geometry");
            return 1;
        }

        return restore_watchdog_start();
    }

    if (!strcmp(argv[myoptind], "dump")) {
        return mtd_dump(*instances[instance]);
    }

    if (!strcmp(argv[myoptind], "restore")) {

        if (!direct_restore) {
            RestoreLock lock;

            if (!lock.locked()) {
                PX4_ERR("FRAM RESTORE: Mutex acquisition failed");
                return 1;
            }

            return restore_reject(
                "Use mtd restore without options");
        }

        return mtd_restore(
            *instances[instance],
            argc - myoptind - 1,
            &argv[myoptind + 1]);
    }

#endif

                if (!strcmp(argv[myoptind], "erase")) {
                        return mtd_erase(*instances[instance]);
                }
        }

        print_usage();
        return 1;
}
