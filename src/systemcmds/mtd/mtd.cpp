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

enum class RestoreState : uint8_t {
    Idle,
    Receiving,
    Validated
};

static pthread_mutex_t restore_mutex =
    PTHREAD_MUTEX_INITIALIZER;

class RestoreLock
{
public:
    RestoreLock()
        : _locked(pthread_mutex_lock(&restore_mutex) == 0)
    {
    }

    ~RestoreLock()
    {
        if (_locked) {
            pthread_mutex_unlock(&restore_mutex);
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
	printf("RESTORE_EXPIRED: %s\n", expired);
    }

    if (argc < 1) {
        return restore_reject("Missing subcommand");
    }

    const char *cmd = argv[0];

    const bool is_begin = strcmp(cmd, "begin") == 0;
    const bool is_status = strcmp(cmd, "status") == 0;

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

        if (!is_begin && !is_status) {
            return restore_fail("Invalid raw geometry");
        }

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

        memcpy(restore_token,
               argv[1],
               RESTORE_TOKEN_LENGTH + 1);

	restore_started_at = hrt_absolute_time();
	restore_last_activity_at = restore_started_at;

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
	       (uint64_t)((now - restore_started_at) / 1000ULL) :
	       (uint64_t)0);

	printf("SESSION_IDLE_MS=%" PRIu64 "\n",
	       active ?
	       (uint64_t)((now - restore_last_activity_at) / 1000ULL) :
	       (uint64_t)0);

	printf("IDLE_TIMEOUT_MS=%" PRIu64 "\n",
	       (uint64_t)(RESTORE_IDLE_TIMEOUT_US / 1000ULL));

	printf("MAX_LIFETIME_MS=%" PRIu64 "\n",
	       (uint64_t)(RESTORE_MAX_LIFETIME_US / 1000ULL));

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

        memcpy(&restore_image[index * RESTORE_BLOCK_SIZE],
               data, RESTORE_BLOCK_SIZE);

	restore_bitmap[byte_index] |= mask;
	restore_received++;

	restore_last_activity_at = hrt_absolute_time();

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

        if (restore_crc != RESTORE_EXPECTED_CRC) {

            printf("RECEIVED_CRC32=%08lx\n",
                   (unsigned long)restore_crc);

            return restore_fail("CRC32 mismatch");
        }

	restore_last_activity_at = hrt_absolute_time();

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
    printf("mtd status | verify | stats | dump | restore\n");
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

    if (!direct_restore) {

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
                PX4_ERR("Driver not running");
                return -1;
        }

        if (instance < 0 || (unsigned)instance >= num_instances) {
                PX4_ERR("invalid instance");
                return -1;
        }

        if (instances[instance] == nullptr) {
                PX4_ERR("Invalid MTD instance");
                return 1;
        }

#if defined(PX4_DIAG_FRAM_WRITETEST)

    // DiagFRAM06A: Read-only command allowlist.
    const char *cmd = argv[myoptind];

    if (strcmp(cmd, "status") != 0 &&
        strcmp(cmd, "stats") != 0 &&
        strcmp(cmd, "verify") != 0 &&
        strcmp(cmd, "dump") != 0 &&
        strcmp(cmd, "restore") != 0) {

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
