# CC27XX Matter OTA Update Guide

This guide describes the process for performing over-the-air (OTA) firmware updates on CC27XX devices running the Matter lighting example application.

## Prerequisites

- CC27XX LaunchPad (LP_EM_CC2755P10, LP_EM_CC2755P20, LP_EM_CC2745R10_Q1, or LP_EM_CC2755R10_BG)
- Thread Border Router (e.g., OTBR on Raspberry Pi) with the device commissioned
- Matter commissioner (chip-tool) set up on a Linux host
- Build environment activated (`source scripts/activate.sh`)

> **Note:** OTA must be explicitly enabled at build time by passing `chip_enable_ota_requestor=true` in your `gn gen` args. The default in `args.gni` is `false`.

## Supported Devices

| Device | Board | Flash | OTA Mode |
|--------|-------|-------|----------|
| CC2755P10 | LP_EM_CC2755P10 | 1 MB | Off-chip only |
| CC2755R10 | LP_EM_CC2755R10_BG | 1 MB | Off-chip only |
| CC2745R10-Q1 | LP_EM_CC2745R10_Q1 | 1 MB | Off-chip only |
| CC2755P20 | LP_EM_CC2755P20 | 2 MB | Off-chip (default) or on-chip |
| CC2755R20 | LP_EM_CC2755P20 | 2 MB | Off-chip (default) or on-chip |

For detailed memory layout and configuration internals, see:
- [CC27XXX10 Off-Chip OTA User Guide](cc27xxx10_ota_user_guide.md)
- [CC27XXX20 Off-Chip OTA User Guide](cc27xxx20_ota_offchip_user_guide.md)
- [CC27XXX20 On-Chip OTA User Guide](cc27xxx20_ota_onchip_user_guide.md)

## Overview

The OTA update process involves:

1. Building an OTA provider application (Linux host)
2. Building an OTA-formatted upgrade image with an incremented version
3. Starting the OTA provider with the upgrade image
4. Commissioning the OTA provider to the Matter network
5. Commissioning the CC27XX device (if not already done)
6. Installing ACL entries so the device can fetch from the provider
7. Triggering the OTA update

## Step 1: Build the OTA Provider

The OTA provider application serves firmware images to devices requesting updates.

```bash
cd {matter-root}
source ./scripts/activate.sh

scripts/examples/gn_build_example.sh examples/ota-provider-app/linux out/ota-provider chip_config_network_layer_ble=false
```

The OTA provider binary will be at `out/ota-provider/chip-ota-provider-app`.

## Step 2: Build the OTA Upgrade Image

Build a new version of the lighting application with incremented version numbers. The default version in `args.gni` is `0x0001` / `"1.0.1+1"` — the upgrade must be higher.

### CC27XXX10 devices (off-chip, e.g., CC2755P10)

```bash
cd {matter-root}/examples/lighting-app/ti/cc27xx

gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P10\" chip_enable_ota_requestor=true matter_software_ver=\"0x0002\" matter_software_ver_str=\"1.0.2+1\""

ninja -C out/debug
```

### CC27XXX20 devices — off-chip (default, e.g., CC2755P20)

```bash
cd {matter-root}/examples/lighting-app/ti/cc27xx

gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P20\" chip_enable_ota_requestor=true matter_software_ver=\"0x0002\" matter_software_ver_str=\"1.0.2+1\""

ninja -C out/debug
```

### CC27XXX20 devices — on-chip (e.g., CC2755P20)

```bash
cd {matter-root}/examples/lighting-app/ti/cc27xx

gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.27.0\" ti_simplelink_board=\"LP_EM_CC2755P20\" chip_enable_ota_requestor=true chip_ti_ota_slot=\"onchip\" matter_software_ver=\"0x0002\" matter_software_ver_str=\"1.0.2+1\""

ninja -C out/debug
```

> **Important:** The `matter_software_ver` value must be higher than the version currently running on the device. The device will reject OTA images with equal or lower version numbers.

The OTA image will be generated at `out/debug/chip-LP_EM_<BOARD>-lighting-example.ota`.

## Step 3: Start the OTA Provider

Copy the OTA image and start the provider application.

```bash
cd out/ota-provider

cp {matter-root}/examples/lighting-app/ti/cc27xx/out/debug/chip-LP_EM_CC2755P20-lighting-example.ota ./

./chip-ota-provider-app --passcode 20202021 --discriminator 22 --secured-device-port 5565 --KVS /tmp/chip_kvs_provider -f chip-LP_EM_CC2755P20-lighting-example.ota -q updateAvailable
```

**Parameters:**
- `--passcode`: Setup passcode for commissioning the provider
- `--discriminator`: Discriminator for discovery
- `--secured-device-port`: Port for Matter communication
- `--KVS`: Key-value store path
- `-f`: Path to the OTA image file
- `-q`: Query response (`updateAvailable` advertises the update)

## Step 4: Commission the OTA Provider

Commission the OTA provider to the Matter network using a distinct node ID (e.g., `2`).

```bash
./chip-tool pairing onnetwork 2 20202021
```

Wait for commissioning to complete successfully.

## Step 5: Commission the CC27XX Device

If the CC27XX device has not been commissioned yet, commission it over BLE into the Thread network.

```bash
./chip-tool pairing ble-thread 1 hex:<thread-dataset> 20202021 3840
```

**Parameters:**
- `1`: Node ID for the lighting device
- `hex:<thread-dataset>`: Active Thread operational dataset (hex encoded). Obtain from your border router: `sudo ot-ctl dataset active -x`
- `20202021`: Setup PIN code
- `3840`: Discriminator

On the LaunchPad, press and hold BTN-2 for more than 5 seconds to start BLE advertising if it has stopped.

## Step 6: Install Access Control Lists (ACL)

Configure ACL entries on the OTA provider to allow the lighting device to query and download.

```bash
./chip-tool accesscontrol write acl '[{"fabricIndex": 1, "privilege": 5, "authMode": 2, "subjects": [112233], "targets": null}, {"fabricIndex": 1, "privilege": 3, "authMode": 2, "subjects": null, "targets": [{"cluster": 41, "endpoint": null, "deviceType": null}]}]' 2 0
```

**Parameters:**
- `2`: Node ID of the OTA provider
- First ACL entry: Admin privileges for the controller (node 112233)
- Second ACL entry: Operate privileges for all nodes on the OTA Provider cluster (0x0029)

## Step 7: Trigger the OTA Update

Announce the OTA provider to the lighting device to trigger the update.

```bash
./chip-tool otasoftwareupdaterequestor announce-otaprovider 2 0 0 0 1 0
```

**Parameters:**
- `2`: Node ID of the OTA provider
- `1`: Node ID of the lighting device (target)

## Monitoring the Update

Monitor the CC27XX device output (UART at 115200 baud) for these log messages:

- `Erasing external slot` (or `Erasing internal slot` for on-chip) — preparing secondary slot
- `Write block X, Y` — writing downloaded blocks to flash
- `Total downloaded bytes: Z` — per-block download progress
- `OTA image downloaded` — download finished
- `Total downloaded bytes: Z` — final byte count
- `Resetting device to kick off MCUBoot` — device reboots
- MCUBoot validates and overwrites primary slot with the new image

> **Note:** CC27XX uses MCUBoot in overwrite mode. After download completes, the device reboots once. MCUBoot copies the new image from the secondary slot to the primary slot, then boots the new firmware.

## Verify the Update

Query the software version after the device reboots and re-joins the Thread network:

```bash
./chip-tool basicinformation read software-version 1 0
```

The version should match the `matter_software_ver` value from the upgrade image (e.g., `0x0002`).

## Troubleshooting

| Issue | Cause | Solution |
|-------|-------|----------|
| QueryImage denied | ACL not installed on provider | Re-run Step 6 |
| Image rejected by device | Upgrade version not higher than current | Rebuild with higher `matter_software_ver` |
| Download stalls or fails | External SPI flash not detected (off-chip mode) | Verify SPI flash wiring (CS/MOSI/MISO/CLK) |
| Device does not reboot after download | MCUBoot signature mismatch | Ensure upgrade image was built with same OTA mode as the running firmware |
| SRP update error: duplicated | Stale SRP entry on border router | Factory-reset device (hold BTN-1 > 10s) or clear SRP entry on OTBR |
| mDNS resolution timeout | Device not discoverable on Thread network | Verify device is attached (check UART logs for "Device Role: ROUTER" or "CHILD") |
