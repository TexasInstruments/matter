/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 * Copyright (c) 2015 Runtime Inc
 * Copyright (c) 2020 Cypress Semiconductor Corporation
 * Copyright (c) 2026` Texas Instruments
 *
 * SPDX-License-Identifier: Apache-2.0
 */
 /*
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */
 /*******************************************************************************/
/*
 *  ======== flash_map_backend.h ========
 *  Configuration File for MCUboot — CC27xx specific
 *
 */
#ifndef __FLASH_MAP_BACKEND_H__
#define __FLASH_MAP_BACKEND_H__

#include "flash_map.h"

#include "mcuboot_config/mcuboot_config.h"
#define FLASH_DEVICE_INDEX_MASK                 (0x7F)
#define FLASH_DEVICE_GET_EXT_INDEX(n)           ((n) & FLASH_DEVICE_INDEX_MASK)
#define FLASH_DEVICE_EXTERNAL_FLAG              (0x80)
#define FLASH_DEVICE_INTERNAL_FLASH             (0x7F)
#define FLASH_DEVICE_EXTERNAL_FLASH(index)      (FLASH_DEVICE_EXTERNAL_FLAG | index)

#ifndef TI_BOOT_EXTERNAL_DEVICE_INDEX
/* assume first(one) SMIF device is used */
#define TI_BOOT_EXTERNAL_DEVICE_INDEX            (0)
#endif

#if defined(DeviceFamily_CC27XXX10)
#define MCUBOOT_SLOT_SIZE           0xDA000   /* 872 KB for P10 (0x6000-0xE0000) */
#elif defined(DeviceFamily_CC27XXX20)
#define MCUBOOT_SLOT_SIZE           0x0E0000  /* 896 KB for P20 */
#endif

#if defined(DeviceFamily_CC27XXX20)
/* CC27XXX20 (2 MB): MCUBoot occupies 24 KB (same as X10). Primary slot
 * starts immediately after MCUBoot at 0x6000. NVS sits at 0x1E0000-0x1E6000,
 * after the secondary slot and before KeyStore/HSM — same layout pattern
 * as X10. Only the secondary slot's physical location differs below.
 */
#define BOOTLOADER_BASE_ADDRESS         0x0
#define BOOT_BOOTLOADER_SIZE            0x6000

/* Primary slot: internal flash, immediately after MCUBoot */
#define BOOT_PRIMARY_1_BASE_ADDRESS     0x6000
#define BOOT_PRIMARY_1_SIZE             0x0E0000

#if defined(TI_OTA_SLOT_OFFCHIP)
/* Off-chip: secondary slot on external SPI flash (1 MB), the
 * same physical chip/pins the CC27XXX10 off-chip build uses (see
 * bsp.h - CC27xx family shares one SPI/flash-CS pinout across all boards).
 * The 896 KB slot fits with 128 KB to spare, same headroom pattern X10
 * already has today (872 KB used of its own 1 MB external chip).
 */
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x0
#define BOOT_SECONDARY_1_SIZE           0x0E0000
#else
/* On-chip (default): secondary slot in internal flash Bank 1 at 0x100000.
 * The gap (0xE6000-0x100000) between primary end and secondary start is
 * due to the Bank 1 boundary — cannot be reclaimed for slot expansion.
 */
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x100000
#define BOOT_SECONDARY_1_SIZE           0x0E0000
#endif
#else
/* CC27XXX10 (1 MB): secondary slot on external SPI flash. Primary slot
 * starts immediately after MCUBoot at 0x6000. NVS (Matter KVS + OpenThread
 * settings, see chip_cc27xx.syscfg) sits at 0xE0000-0xE6000, after the
 * primary slot and before KeyStore/HSM — same layout pattern as X20.
 */
#define BOOTLOADER_BASE_ADDRESS         0x0
#define BOOT_BOOTLOADER_SIZE            0x6000

/* Primary slot: internal flash, immediately after MCUBoot */
#define BOOT_PRIMARY_1_BASE_ADDRESS     0x6000
#define BOOT_PRIMARY_1_SIZE             0xDA000

/* Secondary slot: external SPI flash at address 0x0 (fits in 1 MB) */
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x0
#define BOOT_SECONDARY_1_SIZE           0xDA000
#endif

#endif /* __FLASH_MAP_BACKEND_H__ */
