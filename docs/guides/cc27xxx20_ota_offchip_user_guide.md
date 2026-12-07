# Matter Off-Chip OTA — User Guide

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

The **CC27XXX20** family (CC2755P20, CC2755R20) has 2 MB of internal flash. The secondary/staging slot for OTA lives on **external SPI flash**, leaving internal flash Bank 1 entirely free. OTA support requires external flash with enough free capacity to hold the staging slot (typically 1 MB or greater).

The TI implementation is validated on LP_EM_CC2755P20 which has 1 MB of SPI-supported external flash memory. On a custom board, any SPI flash with sufficient capacity can be used.

This guide documents the exact memory layout, build process, and flashing procedure for CC27XXX20 devices with MCUBoot bootloader and Matter OTA support (overwrite mode, off-chip secondary slot). This is the **default** OTA mode for CC27XXX20 (`chip_ti_ota_slot = "offchip"`). Though the examples use CC2755P20, this document is equally applicable to CC2755R20 devices.

---

## Memory Layout and Flash Slots

### CC27XXX20 (2 MB Internal Flash) — OFF-CHIP OTA

### Internal Flash (2 MB)

| Address Range        | Region         | Size             |
|----------------------|----------------|------------------|
| 0x00000 - 0x06000    | MCUBoot        | 24 KB            |
| 0x06000 - 0xE6000    | Primary Slot   | 896 KB (0xE0000) |
| 0xE6000 - 0x1E0000   | Unused         | ~1 MB            |
| 0x1E0000 - 0x1E6000  | NVS            | 24 KB            |
| 0x1E6000 - 0x1E8000  | KeyStore       | 8 KB             |
| 0x1E8000 - 0x200000  | HSM Firmware   | 96 KB (fixed)    |

### External SPI Flash (1 MB)

| Address Range       | Region         | Size             |
|---------------------|----------------|------------------|
| 0x00000 - 0xE0000   | Secondary Slot | 896 KB (0xE0000) |
| 0xE0000 - 0x100000  | Unused         | 128 KB           |

### Region Details

| Region         | Start    | Size    | Purpose                                    |
|----------------|----------|---------|--------------------------------------------|
| MCUBoot        | 0x00000  | 24 KB   | Bootloader, validates and boots app image  |
| Primary Slot   | 0x06000  | 896 KB  | Running application (entry at 0x6100)      |
| NVS            | 0x1E0000 | 24 KB   | Matter KVS + OpenThread persistent storage |
| KeyStore       | 0x1E6000 | 8 KB    | PSA crypto key storage (ITS)               |
| HSM Firmware   | 0x1E8000 | 96 KB   | Hardware Security Module (reserved)        |
| Secondary Slot | 0x0 (ext)| 896 KB  | OTA staging slot on external SPI flash     |

Primary and secondary slot sizes must match (MCUBoot overwrite mode requirement).

---

## Complete Memory Map

### CC27XXX20 Off-Chip Application Linker View

**Linker Script:** `src/platform/ti/cc27xx/cc27xxx20_freertos_ota.lds`

The secondary slot is addressed entirely at runtime via the NVS driver, not via any linker section.

- Application reset vector: `0x6100` (primary slot base `0x6000` + `0x100` header offset)
- Primary slot header is prepended by imgtool during build with `--slot-size 0x000E0000`

```
MEMORY regions in .lds:
  FLASH (RX)       : ORIGIN = 0x0, LENGTH = 0x200000  (full 2 MB)
  SRAM (RWX)       : ORIGIN = 0x20000000, LENGTH = 0x48000
  CCFG (R)         : ORIGIN = 0x4E020000, LENGTH = 0x800
```

MCUBoot header is **prepended** during build by `imgtool sign` with `--header-size 0x100`.

---

## Configuration Files

All of the addresses below are hardcoded. If you ever need to change the slot size or move a region, every one of these files must be updated together — see [Changing the Slot Size or Offsets](#changing-the-slot-size-or-offsets).

### 1. Flash Map Backend (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h`)

```c
#if defined(DeviceFamily_CC27XXX20)
#define BOOTLOADER_BASE_ADDRESS         0x0
#define BOOT_BOOTLOADER_SIZE            0x6000

#define BOOT_PRIMARY_1_BASE_ADDRESS     0x6000
#define BOOT_PRIMARY_1_SIZE             0x0E0000

#if defined(TI_OTA_SLOT_OFFCHIP)
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x0        // external SPI flash
#define BOOT_SECONDARY_1_SIZE           0x0E0000
#else
#define BOOT_SECONDARY_1_BASE_ADDRESS   0x100000    // internal Bank 1
#define BOOT_SECONDARY_1_SIZE           0x0E0000
#endif
#endif
```

`TI_OTA_SLOT_OFFCHIP` is a preprocessor define set via GN `defines` (in `ti_simplelink_executable.gni`) whenever `chip_ti_ota_slot == "offchip"` (the default) and the target SoC family is `cc27xxx20`. It is added to both the application's compile config and MCUBoot's own compile config.

### 2. MCUBoot Configuration (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h`)

```c
#if !defined(DeviceFamily_CC27XXX20) || defined(TI_OTA_SLOT_OFFCHIP)
#define TI_BOOT_USE_EXTERNAL_FLASH
#endif

/* CC27XXX20 (2 MB, 2 KB sectors): 0x0E0000 / 0x800 = 450 sectors */
#define MCUBOOT_MAX_IMG_SECTORS 450
```

`TI_BOOT_USE_EXTERNAL_FLASH` determines whether MCUBoot's flash-area code treats the secondary slot as `FLASH_DEVICE_EXTERNAL_FLASH(0)` (SPI, via `ext_flash.c`/`bsp_spi_lpf3.c`) or `FLASH_DEVICE_INTERNAL_FLASH`. `MCUBOOT_MAX_IMG_SECTORS` is sized off the slot *size* only and does not change between P20 modes.

### 3. MCUBoot SysConfig (`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg`)

The SysConfig file does not distinguish between P20 on-chip and off-chip modes — it always uses the on-chip values for P20. The actual off-chip switching is handled at compile time by `TI_OTA_SLOT_OFFCHIP` in `flash_map_backend.h` and `TI_BOOT_USE_EXTERNAL_FLASH` in `mcuboot_config.h`.

```javascript
mcuboot.externalFlash  = false;
mcuboot.primaryBase1   = 0x6000;
mcuboot.primarySize1   = 0x0E0000;
mcuboot.secondaryBase1 = 0x100000;
mcuboot.secondarySize1 = 0x0E0000;
```

### 4. SysConfig NVS Settings (`examples/platform/ti/sysconfig/chip_cc27xx.syscfg`)

`NVS2` is how the application's OTA image processor addresses the secondary slot. For off-chip mode it maps to the external SPI flash. `NVS1` is the real Matter/OpenThread settings store.

```javascript
// NVS1: Matter KVS + OT settings - unchanged in both P20 modes
NVS1.internalFlash.regionBase = 0x1E0000;
NVS1.internalFlash.regionSize = 0x6000;

// NVS2: OTA secondary-slot handle - external SPI flash for this mode
if (deviceId.match(/CC27..(R|P)20/i) && !otaSlotOffchip)
{
    // On-chip: internal flash Bank 1
    NVS2.nvsType                   = "Internal";
    NVS2.internalFlash.regionType  = "Pointer";
    NVS2.internalFlash.regionBase  = 0x100000;
    NVS2.internalFlash.regionSize  = 0xE0000;
}
else
{
    // Off-chip: external SPI flash for secondary slot
    NVS2.nvsType   = "External";
    NVS2.$hardware = system.deviceData.board.components.MX25R8035F;
}
```

`otaSlotOffchip` is read from the SysConfig CLI's `--scriptArgs` value, threaded through from the `chip_ti_ota_slot` GN arg (scriptArgs send `"offchip"` or `"onchip"` directly) via `third_party/ti_simplelink_sdk/ti_simplelink_sdk.gni`. The value is comma-joined with the SILK logging define (e.g. `"SL_FALSE,offchip"`) since a space-separated word does not survive reliably as a single shell argument through ninja.

### 5. Application-side slot size and addresses (`third_party/ti_simplelink_sdk/ti_simplelink_executable.gni`)

These values are keyed on `ti_simplelink_soc_family == "cc27xxx20"`:

```gni
# In the "*_header.bin_action" action:
slot_size = "0x000E0000"  # must match BOOT_PRIMARY_1_SIZE / BOOT_SECONDARY_1_SIZE

# In the "*_header.hex" action:
primary_slot_base_address = "0x6000"  # must match BOOT_PRIMARY_1_BASE_ADDRESS
```

### 6. OTA image processor (`src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp`)

```c
#define BOOT_SLOT_SIZE (0x000E0000) /* must match BOOT_SECONDARY_1_SIZE */
```

The application calls `NVS_open(CONFIG_NVSEXTERNAL, ...)` to access the secondary slot. SysConfig binds `CONFIG_NVSEXTERNAL` to the external NVSSPI25X region.

### 7. Build Flag (`src/platform/ti/cc27xx/ota_offchip_config.gni`)

```gni
declare_args() {
  chip_ti_ota_slot = "offchip"
}
```

Default `false` means off-chip OTA — no flag needed in `gn gen`. Has no effect unless `chip_enable_ota_requestor` is also `true`.

---

## Changing the Slot Size or Offsets

The same slot size is encoded in five separate files plus a build flag. There is no automated consistency check — a mismatch builds successfully but fails at runtime.

The primary slot size on P20 off-chip can be increased above 896 KB (Bank 1 is entirely unused in this mode). The external secondary slot must match the primary size (overwrite mode requirement) and must fit within the external flash capacity (1 MB on the LP_EM_CC2755P20 LaunchPad).

### What to decide first

Pick, in order:
1. **New primary slot size** (`primary_size`) — how big the running application's flash region is. Maximum is limited by `0x1E0000 - 0x10000 = 0x1D1000` (~1.82 MB) before NVS on internal flash.
2. **New primary slot base** (`primary_base`) — normally left at `0x10000`.
3. **New secondary slot size** (`secondary_size`) — must equal `primary_size`. Must fit within external flash capacity: `secondary_size <= 0x100000` (1 MB on LaunchPad).
4. **NVS base** (`nvs_base`) — unchanged at `0x1E0000` unless you also need to move NVS.

Sanity-check: `primary_base + primary_size <= 0x1E0000`, and `secondary_size <= 0x100000`.

### Files to edit, in this order

1. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/flash_map_backend.h`** — set `MCUBOOT_SLOT_SIZE`, `BOOT_PRIMARY_1_BASE_ADDRESS`, `BOOT_PRIMARY_1_SIZE`, `BOOT_SECONDARY_1_SIZE` to the new values. `BOOT_SECONDARY_1_BASE_ADDRESS` stays `0x0` (always offset 0 on external flash).
2. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot_config/mcuboot_config.h`** — recompute `MCUBOOT_MAX_IMG_SECTORS = primary_size / 0x800` (2 KB sectors; round up).
3. **`third_party/ti_simplelink_sdk/mcuboot/cc27xx/mcuboot.syscfg`** — set `mcuboot.primaryBase1`, `mcuboot.primarySize1`, `mcuboot.secondarySize1` to match step 1. `mcuboot.secondaryBase1` stays `0x0`.
4. **`examples/platform/ti/sysconfig/chip_cc27xx.syscfg`** — no NVS2 change needed (external mode uses the full external flash component). Move `NVS1.internalFlash.regionBase` if the primary slot's new end pushes past `0x1E0000`.
5. **`third_party/ti_simplelink_sdk/ti_simplelink_executable.gni`** — update `slot_size` (in the `_header.bin_action` action) and `primary_slot_base_address` (in the `_header.hex` action).
6. **`src/platform/ti/cc27xx/OTAImageProcessorImpl.cpp`** — update `BOOT_SLOT_SIZE`.
7. **`src/platform/ti/cc27xx/cc27xxx20_freertos_ota.lds`** — update the comment block and confirm `_resetVecs_base_address` still equals `primary_base + 0x100`.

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
gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P20\" chip_enable_ota_requestor=true"
```

Off-chip is the default for CC2755P20 — no extra flag needed beyond `chip_enable_ota_requestor=true`.

**Output:** `out/debug/build.ninja` configured for CC2755P20 off-chip OTA with:
- imgtool `--slot-size 0x000E0000` (896 KB)
- Primary app link address: 0x10100
- MCUBoot size: 64 KB (0x10000)
- Secondary slot: external SPI flash, offset 0x0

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

The build produces a single combined image: `chip-LP_EM_CC2755P20-lighting-example-mcuboot.hex` (MCUBoot + signed app merged via `oad_merge_tool.py`). It is self-addressed Intel HEX — MCUBoot at `0x0`, app at `0x10000` — so there is only one file to load.

**Before flashing:** confirm the board's external SPI flash is populated and wired (CS on DIO19, MOSI on DIO5, MISO on DIO4, CLK on DIO3). On the LP-EM-CC2755P20 LaunchPad this is present by default. On a custom board, verify these connections before flashing.

### Via UniFlash (recommended first time)

1. **Open UniFlash** and detect your device (XDS110).
2. **Load Image:**
   - Browse to `out/debug/chip-LP_EM_CC2755P20-lighting-example-mcuboot.hex`
   - Load as-is — no address override needed.

**Total flash time:** ~30 seconds (internal flash only; the external SPI flash is not pre-loaded — the OTA image is downloaded wirelessly).

### Via Code Composer Studio (CCS)

1. Create/open a project-less debug session.
2. Connect to core.
3. Use **CCS → Tools → Memory Browser** or the **Load** button with ELF files:
   - Load `chip-LP_EM_CC2755P20-lighting-example.mcubootloader.out` (auto-addressed to 0x0)
   - Load `chip-LP_EM_CC2755P20-lighting-example.out` directly (app already linked at 0x10100)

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
   - Downloads into external SPI flash secondary slot over Matter Bulk Data Transfer (BDX)
   - Verifies signature with MCUBoot
   - On next reboot, MCUBoot overwrites primary with secondary
   - Device boots new firmware

This process is transparent to the OTA Provider and to the Matter OTA cluster protocol — only `OTAImageProcessorImpl.cpp`'s internal `NVS_open(CONFIG_NVSEXTERNAL, ...)` call resolves to the external SPI flash driver instead of internal flash.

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
- Download starts but stops partway through
- No error message

**Causes:**
1. External flash SPI wiring issue — verify CS/MOSI/MISO/CLK pins and that `NVS_open(CONFIG_NVSEXTERNAL, ...)` succeeds.
2. External flash not detected — check that the component is present on the board.

**Solution:** Verify SPI connections match the board component definition. Check that `CONFIG_NVSEXTERNAL` in the generated `ti_drivers_config.c` references `NVSSPI25X_HWAttrs` (not `NVSLPF3`). Enable detail logging (`chip_detail_logging = true` in `args.gni`) to see NVS open/write errors.

### Issue: MCUBoot fails to verify image after download completes

**Symptoms:**
- Download shows 100% complete
- Device reboots
- MCUBoot hangs or boots old image

**Causes:**
1. **Signature mismatch** — image signed with wrong key
2. **Slot size recorded wrong** — imgtool was passed wrong `--slot-size`
3. **Image corruption** — incomplete block write to external flash

**Solutions:**
- Verify imgtool `--slot-size 0x000E0000` in build log
- Check that primary app was linked at `0x6100`: `arm-none-eabi-objdump -h *.out | grep -i "\.text\|\.rodata"`
- Dump external flash at offset 0x0 via UniFlash, verify MCUBoot header magic is present

### Issue: Build uses internal Bank 1 instead of external SPI flash

**Symptom:** Generated `ti_drivers_config.c` shows `CONFIG_NVSEXTERNAL` as `NVSLPF3` (internal) instead of `NVSSPI25X` (external).

**Causes:**
1. Stale `out/` directory from a previous `gn gen` with `chip_ti_ota_slot="onchip"` — always re-run `gn gen` (not just `ninja`) after changing the flag.
2. `ti_simplelink_board` is not `LP_EM_CC2755P20` — the flag has no effect on other boards.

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
| Secondary Location  | External SPI flash, offset 0x0         |
| MCUBoot Size        | 24 KB (0x6000)                         |
| NVS Start           | 0x1E0000                               |
| KeyStore Start      | 0x1E6000                               |
| Build flag          | none required (off-chip is default)    |

