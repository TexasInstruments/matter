/*
 * Copyright (c) 2026 Texas Instruments Incorporated
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#define MCUBOOT_DOWNGRADE_PREVENTION
#define MCUBOOT_HAVE_LOGGING 1
#define MCUBOOT_IMAGE_NUMBER 1

/* Device-specific sector counts (2 KB sectors for CC27xx):
 * CC27XXX10 (1M): 0xDA000 / 0x800  = 436 sectors
 * CC27XXX20 (2M): 0x0E0000 / 0x800 = 450 sectors
 */
#if defined(DeviceFamily_CC27XXX10)
#define MCUBOOT_MAX_IMG_SECTORS 436
#elif defined(DeviceFamily_CC27XXX20)
#define MCUBOOT_MAX_IMG_SECTORS 450
#endif

#define MCUBOOT_OVERWRITE_ONLY
#define MCUBOOT_SIGN_EC256
#define MCUBOOT_USE_FLASH_AREA_GET_SECTORS
#define MCUBOOT_USE_TI_CRYPTO
#define MCUBOOT_VALIDATE_PRIMARY_SLOT
#define MCUBOOT_WATCHDOG_FEED()                                                \
    {}

/* Secondary slot location:
 * - CC27XXX20 (2 MB): internal flash Bank 1 by default (on-chip OTA), or
 *   external SPI flash when TI_OTA_SLOT_OFFCHIP is defined (off-chip
 *   OTA - see src/platform/ti/cc27xx/ota_offchip_config.gni).
 * - CC27XXX10 (1 MB): external SPI flash, not enough internal flash for two slots.
 */
#if !defined(DeviceFamily_CC27XXX20) || defined(TI_OTA_SLOT_OFFCHIP)
#define TI_BOOT_USE_EXTERNAL_FLASH
#endif

#define MCUBOOT_DOWNGRADE_PREVENTION_SECURITY_COUNTER 0

#ifdef MCUBOOT_DATA_SHARING
#define MCUBOOT_SHARED_DATA_BASE 0x20000000
#define MCUBOOT_SHARED_DATA_SIZE 0x400
#endif

#if defined(TI_BOOT_USE_EXTERNAL_FLASH) && (!defined(MCUBOOT_OVERWRITE_ONLY) || defined(MCUBOOT_DIRECT_XIP))
#error "If external flash is configured, only MCUBOOT_OVERWRITE_ONLY is supported"
#endif
