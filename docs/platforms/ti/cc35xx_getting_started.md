# CC35XX Matter Getting Started Guide

## Prerequisites

**Hardware:**
- LP-EM-CC35X1 Rev A LaunchPad
- XDS110 Programmer/Debugger

**Software:**
- Ubuntu 24.04 (host machine)
- SimpleLink Wi-Fi SDK `10.30.00.18`
- SysConfig `1.29.2`
- SimpleLink Wi-Fi Toolbox `4.4.14`
- cmake `3.21.3`
- arm gnu toolchain `12.3.rel1`

> **Note:** 
>- The SimpleLink Wi-Fi SDK `10.30.00.18` is included as a git submodule and fetched via `checkout_submodules.py`
>- SysConfig and SimpleLink Wi-Fi Toolbox can be either installed separately or can be installed with SimpleLink Wi-Fi SDK `10.30.00.18` installer. The SDK installer provides a Toolbox that runs on Ubuntu 24.04.

---

## Overview

This guide covers the environment setup required to build and flash a Matter example to the TI CC35XX LaunchPad.

The TI CC35XX currently supports the **lighting-app** example demonstrating the use of the OnOff cluster. The On/Off operations are emulated through the status of the red LED on the LaunchPad.

---

## 1. Install Build Dependencies

> **Note:** The following steps assume a Linux host running **Ubuntu 24.04**.

```bash
sudo apt-get install git gcc g++ pkg-config libssl-dev libdbus-1-dev libglib2.0-dev \
  libavahi-client-dev ninja-build python3-venv python3-dev python3-pip unzip \
  libgirepository1.0-dev libcairo2-dev libreadline-dev
```

## 2. Clone the TI Matter Repository

```bash
# Clone the TI fork of Matter repository
git clone https://github.com/TexasInstruments/matter.git
cd matter

# Checkout the latest available Matter release tag with CC35xx support
git checkout <CC35xx-Release-Tag>

# Pull platform submodules
# The linux platform is included to support building the chip-tool and ota-provider examples on the host machine
./scripts/checkout_submodules.py --shallow --platform cc35xx linux --recursive

# Bootstrap the build environment (one-time setup, may take several minutes)
source ./scripts/bootstrap.sh
```

> **Note:** After the one-time bootstrap, activate the environment in every new shell before building:
> ```bash
> source ./scripts/activate.sh
> ```

## 3. Setup the SimpleLink Wi-Fi SDK

1. Install cmake and arm gnu toolchain if not present.

2. Navigate to the SimpleLink Wi-Fi SDK submodule directory:

```bash
cd third_party/ti_simplelink_sdk/repo_cc35xx
```
3. Set appropriate paths to SYSCONFIG_TOOL, SIMPLELINK_WIFI_TOOLBOX_INSTALL_DIR, CMAKE, GCC_ARMCOMPILER in **imports.mak** file in the SDK root.

4. Run the following command to build library archives needed for building the Matter application:

```bash
make GENERATOR=Ninja build-gcc
```

---

## 4. Build the Examples

Once the environment is set up, refer to the README of the example for the build
steps and the commissioning and control steps with CHIP Tool:
- [lighting-app](../../../examples/lighting-app/ti/cc35xx/README.md)
- [evse-app](../../../examples/evse-app/ti/cc35xx/README.md)
- [electric-meter-app](../../../examples/electric-meter-app/ti/cc35xx/README.md)

For additional environment setup or build related documentation, see the [Matter Building Guide](https://project-chip.github.io/connectedhomeip-doc/guides/BUILDING.html).

---

## 5. Program the Board

These steps are common to all CC35XX examples. Replace `<example>` with the example name, for example `lighting-app`. Run them from the
SimpleLink Wi-Fi Toolbox installation directory, after the example has been built.

1. After every fresh build, run the following command once, before programming the device:

```bash
./simplelink-wifi-toolbox programmer -i XDS110 -param1 auto bind_device \
  --tool_settings {matter-root}/examples/<example>/ti/cc35xx/out/debug/toolbox/tool_settings.json \
  --action_params_json {matter-root}/examples/<example>/ti/cc35xx/out/debug/toolbox/action_params.json \
  --activation_type sdk_example_key
```

If this step is skipped, programming fails while loading the programming instructions image:

```
Reading binary file: {matter-root}/examples/<example>/ti/cc35xx/out/debug/toolbox/programming_instructions_image.sign.bin
Loading binary using bulk function
Download process failed.
Error message: Last operation <function PyXds110._secap_bulk_write at 0x...> return error code -1141 stopping process
Failed loading binary with error code: -1141
```

2. Program the image:

```bash
sudo ./simplelink-wifi-toolbox programmer -i XDS110 -param1 auto programming \
  --tool_settings {matter-root}/examples/<example>/ti/cc35xx/out/debug/toolbox/tool_settings.json --verbose
```

For more details on programming with the Wi-Fi Toolbox, refer to the [Programmer User Guide](https://dev.ti.com/tirex/explore/content/simplelink_wifi_sdk_10_30_00_18/docs/WiFi-toolbox/html/WiFi-toolbox/programmer_index.html#programmer-user-s-guide).
