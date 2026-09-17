# Matter On-Chip OTA — User Guide

## Supported Devices

| Device | Product Page | LaunchPad |
|--------|-------------|-----------|
| CC2755P20 | [ti.com/product/CC2755P20](https://www.ti.com/product/CC2755P20) | LP_EM_CC2755P20 |
| CC2755R20 | [ti.com/product/CC2755R20](https://www.ti.com/product/CC2755R20) | Use LP_EM_CC2755P20 (CC2755R20 LaunchPad not yet available) |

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

The **CC27XXX20** family (CC2755P20, CC2755R20) has 2 MB of internal flash, which is large enough to hold both the running application (primary slot) and the OTA staging image (secondary slot) on-chip. This eliminates external SPI flash, reducing BOM cost and improving OTA download/verify speed.

The TI implementation is validated on LP_EM_CC2755P20. On a custom board with a CC27XXX20 device, the same layout applies.

This guide documents the exact memory layout, build process, and flashing procedure for CC27XXX20 devices with MCUBoot bootloader and Matter OTA support (overwrite mode). Though the examples use CC2755P20, this document is equally applicable to CC2755R20 devices.

---

## Memory Layout and Flash Slots

### CC27XXX20 (2 MB Internal Flash) — ON-CHIP OTA

### Internal Flash (2 MB)

| Address Range        | Region         | Size             |
|----------------------|----------------|------------------|
| 0x00000 - 0x06000    | MCUBoot        | 24 KB            |
| 0x06000 - 0xE6000    | Primary Slot   | 896 KB (0xE0000) |
| 0xE6000 - 0x100000   | Bank 0/1 gap   | 104 KB           |
| 0x100000 - 0x1E0000  | Secondary Slot | 896 KB (0xE0000) |
| 0x1E0000 - 0x1E6000  | NVS            | 24 KB            |
| 0x1E6000 - 0x1E8000  | KeyStore       | 8 KB             |
| 0x1E8000 - 0x200000  | HSM Firmware   | 96 KB (fixed)    |

### Region Details

| Region         | Start    | Size    | Purpose                                    |
|----------------|----------|---------|--------------------------------------------|
| MCUBoot        | 0x00000  | 24 KB   | Bootloader, validates and boots app image  |
| Primary Slot   | 0x06000  | 896 KB  | Running application (entry at 0x6100)      |
| Bank 0/1 gap   | 0xE6000  | 104 KB  | Cannot be used (Bank 1 boundary at 0x100000)|
| Secondary Slot | 0x100000 | 896 KB  | OTA staging slot (internal flash, Bank 1)  |
| NVS            | 0x1E0000 | 24 KB   | Matter KVS + OpenThread persistent storage |
| KeyStore       | 0x1E6000 | 8 KB    | PSA crypto key storage (ITS)               |
| HSM Firmware   | 0x1E8000 | 96 KB   | Hardware Security Module (reserved)        |

Primary and secondary slot sizes must match (MCUBoot overwrite mode requirement).

---

## Complete Memory Map

### Linker Script Context (OTA Enabled, CC27XXX20)

**Linker Script:** `src/platform/ti/cc27xx/cc27xxx20_freertos_ota.lds`

Application is linked at `0x6100` (primary slot base 0x6000 + MCUBoot header 0x100).

```
MEMORY regions in .lds:
  FLASH (RX)       : ORIGIN = 0x0, LENGTH = 0x200000  (full 2 MB)
  SRAM (RWX)       : ORIGIN = 0x20000000, LENGTH = 0x48000
  CCFG (R)         : ORIGIN = 0x4E020000, LENGTH = 0x800
```

MCUBoot header is **prepended** during build by `imgtool sign` with `--header-size 0x100`.

---

## Configuration Files

All of the addresses below are **hardcoded to CC27XXX20 on-chip values**. If you ever need to change the slot size or move a region, every one of these six files must be updated together and kept consistent — see [Changing the Slot Size or Offsets](#changing-the-slot-size-or-offsets) for a step-by-step walkthrough.

### 1. Flash Map Backend (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h`)

This is MCUBoot's own view of the flash layout — read by the MCUBoot bootloader binary itself.

```c
#define MCUBOOT_SLOT_SIZE           0x0E0000  /* 896 KB */

#define BOOTLOADER_BASE_ADDRESS         0x0
#define BOOT_BOOTLOADER_SIZE            0x6000

/* Primary slot: internal flash, immediately after MCUBoot */
#define BOOT_PRIMARY_1_BASE_ADDRESS     0x6000
#define BOOT_PRIMARY_1_SIZE             0x0E0000

/* Secondary slot: internal flash Bank 1 (on-chip OTA) */
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x100000
#define BOOT_SECONDARY_1_SIZE           0x0E0000
```

### 2. MCUBoot Configuration (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h`)

`MCUBOOT_MAX_IMG_SECTORS` must be large enough to cover the slot size at the device's flash sector size (2 KB for CC27xx).

```c
/* CC27XXX20 (2 MB, 2 KB sectors): 0x0E0000 / 0x800 = 450 sectors */
#define MCUBOOT_MAX_IMG_SECTORS 450
```

### 3. MCUBoot SysConfig (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg`)

A second, independent copy of the slot layout, consumed by SysConfig tool when generating the MCUBoot bootloader's own build. Must agree with `flash_map_backend.h` above.

```javascript
mcuboot.externalFlash  = false;
mcuboot.primaryBase1   = 0x6000;
mcuboot.primarySize1   = 0x0E0000;
mcuboot.secondaryBase1 = 0x100000;
mcuboot.secondarySize1 = 0x0E0000;
```

### 4. SysConfig NVS Settings (`examples/platform/ti/sysconfig/chip_cc27xx.syscfg`)

`NVS2` is not real NVS storage — it's how the *application's* OTA image processor addresses the secondary slot. Its `regionBase`/`regionSize` must match `BOOT_SECONDARY_1_BASE_ADDRESS`/`BOOT_SECONDARY_1_SIZE` above. `NVS1` is the real Matter/OpenThread settings store and must live somewhere that doesn't overlap any slot.

```javascript
NVS1.internalFlash.regionBase = 0x1E0000;   // NVS after secondary slot
NVS1.internalFlash.regionSize = 0x6000;     // 24 KB

NVS2.nvsType                   = "Internal";
NVS2.internalFlash.regionType  = "Pointer";
NVS2.internalFlash.regionBase  = 0x100000;  // Point directly to secondary slot
NVS2.internalFlash.regionSize  = 0xE0000;   // 896 KB
```

### 5. Application-side slot size and addresses (`third_party/ti_simplelink_sdk/ti_simplelink_executable.gni`)

The application build signs and relocates the image using its own copies of the slot size and primary slot base address:

```gni
# In the "*_header.bin_action" action:
slot_size = "0x000E0000"  # must match BOOT_PRIMARY_1_SIZE / BOOT_SECONDARY_1_SIZE

# In the "*_header.hex" action:
primary_slot_base_address = "0x6000"  # must match BOOT_PRIMARY_1_BASE_ADDRESS
```

### 6. OTA image processor (`src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp`)

The running application also needs to know the secondary slot's size, to compute how many flash sectors to erase before writing a downloaded image:

```c
#define BOOT_SLOT_SIZE (0x000E0000) /* must match BOOT_SECONDARY_1_SIZE */
```

---

## Changing the Slot Size or Offsets

The slot layout is duplicated across six source files. There is no automated consistency check — a mismatch builds successfully but fails at runtime. You must update **all of them together**.

The gap (0xE6000 - 0x100000) between primary and secondary slots exists because the secondary slot must be in Bank 1 (0x100000+) for performance during OTA download. The gap cannot be reclaimed for slot expansion.

### Rules

- `primary_size` must equal `secondary_size` (MCUBoot overwrite mode requirement)
- `secondary_base + secondary_size + NVS_size + KeyStore_size` must be `<= 0x1E8000` (HSM firmware starts there)
- `primary_base` is `0x6000` (immediately after the 24 KB MCUBoot region)

### Step-by-step example: Expand both slots to maximum

The secondary slot ceiling is 0x1E0000 (NVS must start there). Max secondary size = 0x1E0000 - 0x100000 = 0xE0000 (896 KB) — which is already the current value. The slot size is already maximized given the Bank 1 constraint.

### Files to edit when changing slot size

**File 1:** `third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h` — `BOOT_PRIMARY_1_SIZE`, `BOOT_SECONDARY_1_SIZE`, `MCUBOOT_SLOT_SIZE`

**File 2:** `third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h` — `MCUBOOT_MAX_IMG_SECTORS = new_slot_size / 0x800`

**File 3:** `third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg` — `mcuboot.primarySize1`, `mcuboot.secondarySize1`

**File 4:** `examples/platform/ti/sysconfig/chip_cc27xx.syscfg` — `NVS2.internalFlash.regionSize` (must match secondary size)

**File 5:** `third_party/ti_simplelink_sdk/ti_simplelink_executable.gni` — `slot_size`

**File 6:** `src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp` — `BOOT_SLOT_SIZE`

**File 7:** `src/platform/ti/cc27xx/cc27xxx20_freertos_ota.lds` — update comments, confirm `_resetVecs_base_address = 0x6100`

### After editing

1. `rm -rf out/debug` — always clean rebuild after layout changes.
2. `gn gen out/debug --args="..."` + `ninja -C out/debug`
3. Reflash the combined `*-mcuboot.hex` (both MCUBoot and app are affected).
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
gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P20\" chip_enable_ota_requestor=true chip_ti_ota_slot=\"onchip\""
```

`chip_ti_ota_slot="onchip"` selects on-chip OTA (secondary slot in internal flash Bank 1).

**Output:** `out/debug/build.ninja` configured for CC2755P20 on-chip OTA with:
- imgtool `--slot-size 0x000E0000` (896 KB)
- Primary app link address: 0x6100
- MCUBoot size: 24 KB (0x6000)
- Secondary slot: internal (0x100000)

### 4. Build

```bash
ninja -C out/debug
```

---

## Build Artifacts

After `ninja -C out/debug`, these files are in `out/debug/`. All file names share the prefix `chip-LP_EM_CC2755P20-lighting-example`.

| Suffix                  | Description                              | Size       | Usage                    |
|-------------------------|------------------------------------------|------------|--------------------------|
| `.out`                  | Application ELF, linked at 0x6100        | ~500-800 KB| CCS debugging            |
| `.hex`                  | Application Intel HEX (no MCUBoot header)| ~500-800 KB| Not used with OTA        |
| `_noheader.bin`         | Raw binary, CCFG/SCFG stripped           | ~500-800 KB| Input to imgtool         |
| `_header.bin`           | Signed image, padded to slot size        | 896 KB     | Intermediate             |
| `_header.hex`           | Signed image, shifted to load at 0x6000  | 896 KB     | Intermediate             |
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
  --slot-size 0x000E0000 \
  --version 1.0.1+1 \
  --pad-header \
  --pad \
  --key root-ec-p256.pem \
  chip-LP_EM_CC2755P20-lighting-example_noheader.bin \
  chip-LP_EM_CC2755P20-lighting-example_header.bin
```

---

## Flashing Procedure

The build produces a single combined image: `chip-LP_EM_CC2755P20-lighting-example-mcuboot.hex` (MCUBoot + signed app merged via `oad_merge_tool.py`). It is self-addressed Intel HEX — MCUBoot at `0x0`, app at `0x6000` — so there is only one file to load.

### Via UniFlash (recommended first time)

1. **Open UniFlash** and detect your device (XDS110).
2. **Load Image:**
   - Browse to `out/debug/chip-LP_EM_CC2755P20-lighting-example-mcuboot.hex`
   - Load as-is — no address override needed.

**Total flash time:** ~30 seconds (all internal flash, no SPI latency).

### Via Code Composer Studio (CCS)

1. Create/open a project-less debug session.
2. Connect to core.
3. Use **CCS → Tools → Memory Browser** or the **Load** button with ELF files:
   - Load `chip-LP_EM_CC2755P20-lighting-example.mcubootloader.out` (auto-addressed to 0x0)
   - Load `chip-LP_EM_CC2755P20-lighting-example.out` directly (app already linked at 0x6100, which is inside the primary slot)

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
   ./chip-ota-provider-app --filepath chip-LP_EM_CC2755P20-lighting-example.ota
   ```

4. **Trigger OTA on device** — Matter cluster sends update to device, which:
   - Downloads into secondary slot (0x100000) over Matter Bulk Data Transfer (BDX)
   - Verifies signature with MCUBoot
   - On next reboot, MCUBoot overwrites primary with secondary
   - Device boots new firmware

---

## Troubleshooting

### Issue: Build fails with imgtool error about slot-size

**Symptom:**
```
ERROR: imgtool.py: Slot size 0x000E0000 does not align with sector size
```

**Cause:** `MCUBOOT_MAX_IMG_SECTORS` mismatch.

**Solution:** Verify in `mcuboot_config.h`:
```c
#define MCUBOOT_MAX_IMG_SECTORS 450  // 0xE0000 / 0x800 = 450
```

### Issue: OTA download stalls or fails

**Symptoms:**
- Download gets partway through, then stops
- No error message

**Cause:** `NVS2.internalFlash.regionBase` in `chip_cc27xx.syscfg` does not match `BOOT_SECONDARY_1_BASE_ADDRESS` in `flash_map_backend.h`. The application is writing the OTA image to the wrong address.

**Solution:** Verify both values are identical (`0x100000`). See [Configuration Files](#configuration-files) for the full list of locations that must agree.

### Issue: MCUBoot fails to verify image after download completes

**Symptoms:**
- Download shows 100% complete
- Device reboots
- MCUBoot hangs or boots old image

**Causes:**
1. **Signature mismatch** — image signed with wrong key
2. **Slot size recorded wrong** — imgtool was passed wrong `--slot-size`
3. **Layout mismatch** — one of the six files in [Configuration Files](#configuration-files) was changed without updating the others

**Solutions:**
- Verify imgtool `--slot-size 0x000E0000` in build log
- Check that primary app was linked at `0x6100`: `arm-none-eabi-objdump -h *.out | grep -i "\.text\|\.rodata"`
- Read back secondary slot from flash: use CCS Memory Browser at 0x100000, verify MCUBoot header magic is present

### Issue: Application hangs after successful boot of new image

**Symptoms:** OTA completes, MCUBoot boots new image, application freezes immediately.

**Causes:**
1. **Link address mismatch** — verify linker script has `_resetVecs_base_address = 0x6100`
2. **NVS region overlap** — verify `NVS1.regionBase = 0x1E0000`, `regionSize = 0x6000` in `chip_cc27xx.syscfg`

### Issue: Build fails with imgtool key errors

**Symptoms:** `ERROR: imgtool.py: Unknown key type (EC256)` or `failed to sign image`

**Causes:**
1. Wrong imgtool version — update `repo_cc23xx_cc27xx` submodule
2. Key file missing or wrong path — verify `root-ec-p256.pem` path in `ti_simplelink_executable.gni`

---

## Quick Reference

| Parameter           | Value                                  |
|---------------------|----------------------------------------|
| Board               | LP_EM_CC2755P20                        |
| DeviceFamily Define | DeviceFamily_CC27XXX20                 |
| soc_family          | cc27xxx20                              |
| Slot Size           | 896 KB (0xE0000)                       |
| imgtool --slot-size | 0x000E0000                             |
| Primary Start       | 0x6000                                 |
| Primary App Link    | 0x6100                                 |
| Secondary Start     | 0x100000 (internal Bank 1)             |
| MCUBoot Size        | 24 KB (0x6000)                         |
| NVS Start           | 0x1E0000                               |
| KeyStore Start      | 0x1E6000                               |
| Build flag          | chip_ti_ota_slot="onchip"              |
