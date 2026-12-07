# Matter Off-Chip OTA — User Guide

## Supported Devices

| Device | Product Page | LaunchPad |
|--------|-------------|-----------|
| CC2755P10 | [ti.com/product/CC2755P10](https://www.ti.com/product/CC2755P10) | LP_EM_CC2755P10 |
| CC2755R10 | [ti.com/product/CC2755R10](https://www.ti.com/product/CC2755R10) | LP_EM_CC2755R10_BG |
| CC2745R10-Q1 | [ti.com/product/CC2745R10-Q1](https://www.ti.com/product/CC2745R10-Q1) | LP_EM_CC2745R10_Q1 |

---

## Table of Contents

1. [Introduction](#introduction)
2. [Memory Layout and Flash Slots](#memory-layout-and-flash-slots)
3. [Complete Memory Map](#complete-memory-map)
4. [Configuration Files](#configuration-files)
5. [Changing the Slot Size or Offsets](#changing-the-slot-size-or-offsets)
6. [Step-by-Step Build and Flash Instructions](#step-by-step-build-and-flash-instructions)
7. [Build Artifacts](#build-artifacts)
8. [Flashing Procedure](#flashing-procedure)
9. [Subsequent OTA Updates](#subsequent-ota-updates)
10. [Troubleshooting](#troubleshooting)
11. [Quick Reference](#quick-reference)

---

## Introduction

The **CC27XXX10** family (CC2755P10, CC2755R10) has 1 MB of internal flash. The running application (primary slot) fits in internal flash, but there is no room for a secondary (staging) slot alongside it. OTA support requires external flash with enough free capacity to hold the staging slot (typically 1 MB or greater).

The TI implementation is validated on LP_EM_CC2755P10 which has 1 MB of SPI-supported external flash memory. On a custom board, any SPI flash with sufficient capacity can be used.

This guide documents the exact memory layout, build process, and flashing procedure for CC27XXX10 devices with MCUBoot bootloader and Matter OTA support (overwrite mode). Though the examples use CC2755P10, this document is equally applicable to CC2755R10 devices.

---

## Memory Layout and Flash Slots

### CC27XXX10 (1 MB Internal Flash) — OFF-CHIP OTA

### Internal Flash (1 MB)

| Address Range       | Region         | Size             |
|---------------------|----------------|------------------|
| 0x00000 - 0x06000   | MCUBoot        | 24 KB            |
| 0x06000 - 0xE0000   | Primary Slot   | 872 KB (0xDA000) |
| 0xE0000 - 0xE6000   | NVS            | 24 KB            |
| 0xE6000 - 0xE8000   | KeyStore       | 8 KB             |
| 0xE8000 - 0x100000  | HSM Firmware   | 96 KB (fixed)    |

### External SPI Flash (1 MB)

| Address Range       | Region         | Size             |
|---------------------|----------------|------------------|
| 0x00000 - 0xDA000   | Secondary Slot | 872 KB (0xDA000) |
| 0xDA000 - 0x100000  | Unused         | 152 KB           |

### Region Details

| Region         | Start    | Size    | Purpose                                    |
|----------------|----------|---------|--------------------------------------------|
| MCUBoot        | 0x00000  | 24 KB   | Bootloader, validates and boots app image  |
| Primary Slot   | 0x06000  | 872 KB  | Running application (entry at 0x6100)      |
| NVS            | 0xE0000  | 24 KB   | Matter KVS + OpenThread persistent storage |
| KeyStore       | 0xE6000  | 8 KB    | PSA crypto key storage (ITS)               |
| HSM Firmware   | 0xE8000  | 96 KB   | Hardware Security Module (reserved)        |
| Secondary Slot | 0x0 (ext)| 872 KB  | OTA staging slot on external SPI flash     |

Primary and secondary slot sizes must match (MCUBoot overwrite mode requirement).

---

## Complete Memory Map

### Linker Script Context (OTA Enabled, CC27XXX10)

**Linker Script:** `src/platform/ti/cc27xx/cc27xxx10_freertos_ota.lds`

Application is linked at `0x6100` (primary slot base 0x6000 + MCUBoot header 0x100).

```
MEMORY regions in .lds:
  FLASH (RX)       : ORIGIN = 0x0, LENGTH = 0x100000  (full 1 MB)
  SRAM (RWX)       : ORIGIN = 0x20000000, LENGTH = 0x48000
  CCFG (R)         : ORIGIN = 0x4E020000, LENGTH = 0x800
```

MCUBoot header is **prepended** during build by `imgtool sign` with `--header-size 0x100`.

---

## Configuration Files

All of the addresses below are hardcoded to CC27XXX10 values. If you need to change the slot size or move a region, every one of these files must be updated together and kept consistent — see [Changing the Slot Size or Offsets](#changing-the-slot-size-or-offsets).

### 1. Flash Map Backend (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h`)

This is MCUBoot's own view of the flash layout — read by the MCUBoot bootloader binary itself.

```c
#if defined(DeviceFamily_CC27XXX10)
#define BOOTLOADER_BASE_ADDRESS         0x0
#define BOOT_BOOTLOADER_SIZE            0x6000          // 24 KB

#define BOOT_PRIMARY_1_BASE_ADDRESS     0x6000
#define BOOT_PRIMARY_1_SIZE             0xDA000         // 872 KB

#define BOOT_SECONDARY_1_BASE_ADDRESS   0x0             // external SPI flash, offset 0
#define BOOT_SECONDARY_1_SIZE           0xDA000         // 872 KB (must match primary)
#endif
```

### 2. MCUBoot Configuration (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h`)

`MCUBOOT_MAX_IMG_SECTORS` must be large enough to cover the slot size at the device's flash sector size (2 KB for CC27xx).

```c
/* CC27XXX10 (1 MB, 2 KB sectors): 0xDA000 / 0x800 = 436 sectors */
#define MCUBOOT_MAX_IMG_SECTORS 436

/* P10 always uses external flash for the secondary slot */
#define TI_BOOT_USE_EXTERNAL_FLASH
```

### 3. MCUBoot SysConfig (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg`)

This must match with `flash_map_backend.h` that was shown in [1. Flash Map Backend](#1-flash-map-backend-third_partyti_simplelink_sdkmcubootcc27xxflash_map_backendh).

```javascript
mcuboot.externalFlash  = true;
mcuboot.primaryBase1   = 0x6000;
mcuboot.primarySize1   = 0xDA000;
mcuboot.secondaryBase1 = 0x0;       // external SPI flash, offset 0
mcuboot.secondarySize1 = 0xDA000;
```

### 4. SysConfig NVS Settings (`examples/platform/ti/sysconfig/chip_cc27xx.syscfg`)

`NVS2` is how the application's OTA image processor addresses the secondary slot. `NVS1` is the real Matter/OpenThread settings store.

```javascript
// CC27XXX10 (1 MB): NVS after primary slot, before KeyStore/HSM
NVS1.internalFlash.regionBase = 0xE0000;
NVS1.internalFlash.regionSize = 0x6000;  // 24 KB

// NVS2: always external SPI flash for P10
NVS2.nvsType   = "External";
NVS2.$hardware = system.deviceData.board.components.MX25R8035F;
```

### 5. Application-side slot size and addresses (`third_party/ti_simplelink_sdk/ti_simplelink_executable.gni`)

The application build signs and relocates the image using its own copies of the slot size and primary slot base address:

```gni
# In the "*_header.bin_action" action:
slot_size = "0x000DA000"  # must match BOOT_PRIMARY_1_SIZE / BOOT_SECONDARY_1_SIZE

# In the "*_header.hex" action:
primary_slot_base_address = "0x6000"  # must match BOOT_PRIMARY_1_BASE_ADDRESS
```

### 6. OTA image processor (`src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp`)

The running application needs to know the secondary slot's size to compute how many flash sectors to erase before writing a downloaded image:

```c
#define BOOT_SLOT_SIZE (0x000DA000) /* must match BOOT_SECONDARY_1_SIZE */
```

### 7. Build Flag

No additional build flag is needed. OTA is enabled via `chip_enable_ota_requestor=true` in the `gn gen` args.

---

## Changing the Slot Size or Offsets

**The primary slot size on CC27XXX10 is effectively fixed at 872 KB (0xDA000).** The upper bound is set by NVS at 0xE0000, KeyStore at 0xE6000, and HSM at 0xE8000. Reducing it below 872 KB is possible but wastes internal flash.

The external secondary slot size must always match the primary slot size (MCUBoot overwrite mode requirement). It must also fit within the external flash capacity (1 MB on the LP_EM_CC2755P10 LaunchPad).

If you reduce the primary slot and want to capture the freed internal space for NVS or another purpose, the files to edit are:

### Files to edit, in this order

1. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h`** — set `BOOT_PRIMARY_1_SIZE` and `BOOT_SECONDARY_1_SIZE` to the new value. `BOOT_PRIMARY_1_BASE_ADDRESS` is `0x6000` and `BOOT_SECONDARY_1_BASE_ADDRESS` stays `0x0`.
2. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h`** — recompute `MCUBOOT_MAX_IMG_SECTORS = slot_size / 0x800` (2 KB sectors; round up).
3. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg`** — set `mcuboot.primarySize1` and `mcuboot.secondarySize1` to match step 1. `mcuboot.primaryBase1` is `0x6000`, `mcuboot.secondaryBase1` stays `0x0`.
4. **`examples/platform/ti/sysconfig/chip_cc27xx.syscfg`** — `NVS2` uses the full external flash component and does not need to change. `NVS1.internalFlash.regionBase` is `0xE0000` (after primary slot).
5. **`third_party/ti_simplelink_sdk/ti_simplelink_executable.gni`** — update `slot_size` (in the `_header.bin_action` action) and `primary_slot_base_address` (in the `_header.hex` action).
6. **`src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp`** — update `BOOT_SLOT_SIZE`.
7. **`src/platform/ti/cc27xx/cc27xxx10_freertos_ota.lds`** — update the comment block and confirm `_resetVecs_base_address` still equals `primary_base + 0x100`.

### After editing

1. `rm -rf out/debug` — always clean rebuild after layout changes.
2. `gn gen out/debug --args="..."` + `ninja -C out/debug`
3. Reflash the combined `*-mcuboot.hex`.
4. Verify on hardware: flash the merged hex, confirm the app boots, then perform one OTA update end-to-end (download, reboot, new image runs). Address mismatches between files compile fine but fail silently at runtime.

---

## Step-by-Step Build and Flash Instructions

### 1. Clean (optional)

```bash
cd ~/connectedhomeip/examples/lighting-app/ti/cc27xx
rm -rf out/
```

### 2. Activate build environment

```bash
cd ~/connectedhomeip
source ./scripts/activate.sh
cd examples/lighting-app/ti/cc27xx
```

### 3. Generate build files

```bash
gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P10\" chip_enable_ota_requestor=true"
```

**Output:** `out/debug/build.ninja` configured for CC27XXX10 with:
- imgtool `--slot-size 0x000DA000` (872 KB)
- Primary app link address: 0x6100
- MCUBoot size: 24 KB (0x6000)
- Secondary slot: external SPI flash, offset 0x0

### 4. Build

```bash
ninja -C out/debug
```

---

## Build Artifacts

After `ninja -C out/debug`, these files are in `out/debug/`. All file names share the prefix `chip-LP_EM_CC2755P10-lighting-example`.

| Suffix                  | Description                              | Size       | Usage                    |
|-------------------------|------------------------------------------|------------|--------------------------|
| `.out`                  | Application ELF, linked at 0x6100        | ~500-800 KB| CCS debugging            |
| `.hex`                  | Application Intel HEX (no MCUBoot header)| ~500-800 KB| Not used with OTA        |
| `_noheader.bin`         | Raw binary, CCFG/SCFG stripped           | ~500-800 KB| Input to imgtool         |
| `_header.bin`           | Signed image, padded to slot size        | 872 KB     | Intermediate             |
| `_header.hex`           | Signed image, shifted to load at 0x6000  | 872 KB     | Intermediate             |
| `.ota`                  | Matter OTA payload (versioned, signed)   | ~500-800 KB| Deploy to OTA Provider   |
| `.mcubootloader.out`    | MCUBoot bootloader ELF                   | ~20 KB     | CCS debugging            |
| `.mcubootloader.hex`    | MCUBoot bootloader Intel HEX             | 24 KB      | Intermediate             |
| `.out.map`              | Linker map                               | -          | Symbol lookup            |
| **`-mcuboot.hex`**      | **MCUBoot + app merged image**           | -          | **Flash this file**      |

### Build command reference (imgtool):

```bash
imgtool.py sign \
  --header-size 0x100 \
  --align 4 \
  --slot-size 0x000DA000 \
  --version 1.0.1+1 \
  --pad-header \
  --pad \
  --key root-ec-p256.pem \
  chip-LP_EM_CC2755P10-lighting-example_noheader.bin \
  chip-LP_EM_CC2755P10-lighting-example_header.bin
```

---

## Flashing Procedure

The build produces a single combined image: `chip-LP_EM_CC2755P10-lighting-example-mcuboot.hex` (MCUBoot + signed app merged via `oad_merge_tool.py`). It is self-addressed Intel HEX — MCUBoot at `0x0`, app at `0x6000` — so there is only one file to load.

**Before flashing:** confirm the board's external SPI flash is populated and wired (CS on DIO19, MOSI on DIO5, MISO on DIO4, CLK on DIO3). On the LP-EM-CC2755P10 LaunchPad this is present by default.

### Via UniFlash (recommended first time)

1. **Open UniFlash** and detect your device (XDS110).
2. **Load Image:**
   - Browse to `out/debug/chip-LP_EM_CC2755P10-lighting-example-mcuboot.hex`
   - Load as-is — no address override needed.

**Total flash time:** ~3 minutes (internal flash is fast; external SPI flash is not pre-loaded during this step — the OTA image is downloaded wirelessly).

### Via Code Composer Studio (CCS)

1. Create/open a project-less debug session.
2. Connect to core.
3. Use **CCS → Tools → Memory Browser** or the **Load** button with ELF files:
   - Load `chip-LP_EM_CC2755P10-lighting-example.mcubootloader.out` (auto-addressed to 0x0)
   - Load `chip-LP_EM_CC2755P10-lighting-example.out` directly (app already linked at 0x6100)

**After first successful boot:** You'll see the Matter logging and are ready for OTA updates.

---

## Subsequent OTA Updates

Once the bootloader + app are flashed once physically, all subsequent updates happen **wirelessly via Matter OTA**:

1. **Increment firmware version** in `examples/lighting-app/ti/cc27xx/args.gni`:
   ```gni
   matter_software_ver = "0x0002"          # Increment
   matter_software_ver_str = "1.0.2+1"    # Increment
   ```

2. **Rebuild:**
   ```bash
   ninja -C out/debug
   ```

3. **Deploy to OTA Provider** — build the `chip-ota-provider-app` from `examples/ota-provider-app/linux`, then run it with the `*.ota` file:
   ```bash
   ./chip-ota-provider-app --filepath chip-LP_EM_CC2755P10-lighting-example.ota
   ```

4. **Trigger OTA on device** — Matter cluster sends update to device, which:
   - Downloads into external SPI flash secondary slot (offset 0x0) over Matter Bulk Data Transfer (BDX)
   - Verifies signature with MCUBoot
   - On next reboot, MCUBoot overwrites primary slot with secondary
   - Device boots new firmware

---

## Troubleshooting

### Issue: Build fails with imgtool error about slot-size

**Symptom:**
```
ERROR: imgtool.py: Slot size 0x000DA000 does not align with sector size
```

**Cause:** `MCUBOOT_MAX_IMG_SECTORS` mismatch.

**Solution:** Verify in `mcuboot_config.h`:
```c
#define MCUBOOT_MAX_IMG_SECTORS 436  // 0xDA000 / 0x800 = 436
```

### Issue: OTA download stalls or fails

**Symptoms:**
- Download starts but stops partway through
- No error message

**Causes:**
1. External flash SPI wiring issue — verify CS/MOSI/MISO/CLK pins and that `NVS_open(CONFIG_NVSEXTERNAL, ...)` succeeds.
2. External flash not detected — check that the component is present on the board.
3. Thread network dropped — verify device is still joined and the OTA Provider is reachable.

**Solution:** Verify SPI connections match the board component definition. Check that `CONFIG_NVSEXTERNAL` in the generated `ti_drivers_config.c` references `NVSSPI25X_HWAttrs`. Enable detail logging (`chip_detail_logging = true` in `args.gni`) to see NVS open/write errors.

### Issue: MCUBoot fails to verify image after download completes

**Symptoms:**
- Download shows 100% complete
- Device reboots
- MCUBoot hangs or boots old image

**Causes:**
1. **Signature mismatch** — image signed with wrong key
2. **Slot size recorded wrong** — imgtool was passed wrong `--slot-size`
3. **Image corruption** — incomplete block write to external flash; `NVS_write` failed silently

**Solutions:**
- Verify imgtool `--slot-size 0x000DA000` in build log
- Check that primary app was linked at `0x6100`: `arm-none-eabi-objdump -h *.out | grep -i "\.text\|\.rodata"`
- Dump external flash at offset 0x0 via UniFlash, verify MCUBoot header magic is present

### Issue: Application hangs after successful boot of new image

**Symptoms:**
- OTA completes, MCUBoot boots new image
- Application starts but freezes immediately

**Causes:**
1. **Link address mismatch** — app linked at 0x6000 but MCUBoot jumps to 0x6100 — verify linker script has `_resetVecs_base_address = 0x6100`.
2. **NVS region overlap** — new app's NVS region overlaps primary slot — verify `NVS1.regionBase = 0xE0000`, `regionSize = 0x6000` in `chip_cc27xx.syscfg`.

### Issue: Build fails with imgtool key errors

**Symptoms:**
```
ERROR: imgtool.py: Unknown key type (EC256)
ERROR: imgtool.py: failed to sign image
```

**Causes:**
1. Wrong imgtool version — update `repo_cc23xx_cc27xx` submodule.
2. Key file missing or wrong path — verify `root-ec-p256.pem` path in `ti_simplelink_executable.gni`.

---

## Quick Reference

| Parameter           | Value                                  |
|---------------------|----------------------------------------|
| Board               | LP_EM_CC2755P10                        |
| DeviceFamily Define | DeviceFamily_CC27XXX10                 |
| soc_family          | cc27xxx10                              |
| Slot Size           | 872 KB (0xDA000)                       |
| imgtool --slot-size | 0x000DA000                             |
| Primary Start       | 0x6000                                 |
| Primary App Link    | 0x6100                                 |
| Secondary Location  | External SPI flash, offset 0x0         |
| MCUBoot Size        | 24 KB (0x6000)                         |
| NVS Start           | 0xE0000                                |
| KeyStore Start      | 0xE6000                                |
| Build flag          | none required                          |
