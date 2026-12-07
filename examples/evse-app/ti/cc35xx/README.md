# Matter EVSE Example Application (CC35XX)

An example application showing the use of [Matter][matter] on the Texas
Instruments CC35XX family of Wireless MCUs. It implements an EV charger (EVSE)
with the Device Energy Management (DEM) cluster, and comes with a manual test
procedure and the SDK's automated Python test scripts.

## Outline

-   [Introduction](#introduction)
-   [Device UI (buttons and LEDs)](#device-ui-buttons-and-leds)
-   [Prerequisites](#prerequisites)
-   [Building](#building)
-   [Programming](#programming)
-   [Viewing logging output](#viewing-logging-output)
-   [Commissioning the board](#commissioning-the-board)
-   [Manual testing](#manual-testing)
-   [Automated testing](#automated-testing)
-   [Troubleshooting](#troubleshooting)
-   [Over-The-Air (OTA) updates](#over-the-air-ota-updates)
-   [TI Support](#ti-support)

---

## Introduction

The application runs these Matter clusters on endpoint 1 of the CC35XX
LaunchPad:

-   Device Energy Management (DEM, cluster `0x98`)
-   Energy EVSE (cluster `0x99`)
-   Energy EVSE Mode (cluster `0x9D`)
-   Device Energy Management Mode (DEMM, cluster `0x9F`)

A PC runs a controller (**chip-tool** for manual tests, the Python controller
for automated tests) that talks to the board over Wi-Fi.

```
 PC                                                    BOARD (cc35xx)
 +----------------------------+     Wi-Fi (Matter)    +-----------------------+
 | chip-tool (manual tests)   | <-------------------> | EVSE firmware (.out)  |
 | Python controller          |                       | 2 buttons, LEDs       |
 | (automated tests)          |                       |                       |
 +----------------------------+                       +-----------------------+
        PC log: console output                            Board log: serial terminal
```

## Device UI (buttons and LEDs)

| Action | Functionality |
| ------ | ------------- |
| Left button (`BTN-1`) long press | Factory reset. Erases the commissioning data, so the board has to be commissioned again. |
| Left button (`BTN-1`) short press | Only prints a line in the board log. |
| Green LED blinking (1 s) | Identify effect in progress. |

Source of this table: `DispatchEvent()` in `src/AppTask.cpp`.

**Commissioning window.** If the board is not commissioned when it starts, it
opens a commissioning window for 300 seconds
(`OPEN_COMMISSIONING_WINDOW_DURATION` in `src/AppTask.cpp`) and logs
`Opened Matter Commissioning Window`. If the window closes before you
commission, reset the board to open it again.

## Prerequisites

**Hardware**

-   LP-EM-CC35X1 Rev A LaunchPad
-   XDS110 programmer/debugger (USB cable to the PC)
-   A 2.4 GHz Wi-Fi network that both the PC and the board can join

**Software (Linux PC, Ubuntu 24.04 recommended)**

-   SimpleLink Wi-Fi SDK `10.30.00.18`
-   SysConfig `1.29.2`
-   SimpleLink Wi-Fi Toolbox `4.4.14`
-   A serial terminal, for example `cutecom`
-   This repository, with the build environment set up once as described in the
    [CC35XX Matter Getting Started Guide][getting-started]

Placeholders used in all commands below:

| Placeholder | Meaning |
| ----------- | ------- |
| `{matter-root}` | The folder where you cloned this repository. |
| `{chip-tool-target}` | The chip-tool build target. This guide uses `linux-x64-chip-tool-clang` as an example; any chip-tool target works. |
| `{sysconfig-dir}` | Where SysConfig is installed. |
| `{wifi-toolbox-dir}` | Where the SimpleLink Wi-Fi Toolbox is installed. |

## Building

Every build command needs the Matter build environment. Use **either** of these
two ways, not both:

-   Prefix the command with `scripts/run_in_build_env.sh "..."`.
-   Or run `source ./scripts/activate.sh` once in the terminal, then run the
    commands directly.

### 1. Build chip-tool

```
cd {matter-root}
scripts/run_in_build_env.sh "./scripts/build/build_examples.py --target {chip-tool-target} --quiet build"
```

Result: `{matter-root}/out/{chip-tool-target}/chip-tool`.

### 2. Build the EVSE firmware

```
cd {matter-root}
source ./scripts/activate.sh
cd examples/evse-app/ti/cc35xx
gn gen out/debug --args="ti_sysconfig_root=\"{sysconfig-dir}\" ti_simplelink_wifi_toolbox_root=\"{wifi-toolbox-dir}\""
ninja -C out/debug
```

Result: `out/debug/chip-LP_EM_CC35X1-evse-example.out` (the firmware). The same
folder also holds a `.bin`, an `.ota` update package, and `toolbox/` (the files
used for flashing).

The EVSE app enables SNTP clock sync (`chip_cc35xx_enable_sntp = true` in its
`args.gni`). The board has no RTC, so the DEM tests need it. To build without
it and save about 5 KB of flash, append `chip_cc35xx_enable_sntp=false` to the
`--args` above. Time-dependent commands then fail with `Unable to get time: bf`.

## Programming

Program the built image onto the LaunchPad with the SimpleLink Wi-Fi Toolbox.
Run the `bind_device` command once after every fresh build, then the programming
command, as described in [Program the Board](../../../../docs/platforms/ti/cc35xx_getting_started.md#5-program-the-board) in the
[CC35XX Getting Started Guide][getting-started]. Use `evse-app` as the example
name.

For a full debug session in Code Composer Studio, see the
[lighting-app README](../../../lighting-app/ti/cc35xx/README.md#code-composer-studio).

## Viewing logging output

The board prints its log on the Application/User UART. Open a serial terminal
on that port (on Linux it appears as `/dev/ttyACM*` or `/dev/ttyUSB*`):

| Parameter | Value |
| --------- | ----- |
| Speed (baud) | `115200` |
| Data bits | `8` |
| Stop bits | `1` |
| Parity | `None` |
| Flow control | `None` |

When something fails, read the PC log (chip-tool or Python test output) to see
**what** the board answered, then the board serial log to see **why**.

## Commissioning the board

Do this once. The first automated test can also do it for you (see
[Automated testing](#automated-testing)).

1.  Reset the board and check the board log for
    `Opened Matter Commissioning Window`. If it is missing, the board is
    probably already commissioned.
2.  Run:

    ```
    cd {matter-root}
    ./out/{chip-tool-target}/chip-tool pairing ble-wifi 1 "<wifi_ssid>" "<wifi_password>" 20202021 3840
    ```

`1` is the node ID that chip-tool assigns to the board; use it in every later
command. `20202021` is the setup passcode and `3840` the discriminator, both
built into the firmware.

**Success:** the PC shows `Successfully finished commissioning step 'SendComplete'`
and the board log shows `Commissioning completed successfully`.

**To commission again from scratch**, factory reset the board with a long press
on `BTN-1`.

## Manual testing

Run each command from `{matter-root}`. In the examples below, `chip-tool` stands
for `./out/{chip-tool-target}/chip-tool`. Every command ends with the node ID
and the endpoint, so `1 1` is node `1`, endpoint `1`.

### Reading the chip-tool output

| You see | Meaning |
| ------- | ------- |
| `Status=0x0` or `Received Command Response Status ... Success` | The board accepted the command. |
| `Status=0x87` | `CONSTRAINT_ERROR`. A value is outside the allowed range. |
| `Status=0xCB` | `INVALID_IN_STATE`. The board is in a state that does not allow the command. |
| `Status=0x1` | `FAILURE`. A general failure. On a valid power adjustment, check the board log for `Unable to get time: bf` (no clock - wait 30-60 s after boot for SNTP sync). |

### Test 1: Read an attribute

```
chip-tool deviceenergymanagement read esastate 1 1
```

Expected: a printed value and no error. `ESAState` of `1` means Online. If this
fails, fix commissioning and Wi-Fi before going further.

### Test 2: Enable the power-adjust capability

`PowerAdjustRequest` is only accepted after a test event trigger gives the board
a power adjustment capability.

```
chip-tool generaldiagnostics test-event-trigger hex:000102030405060708090a0b0c0d0e0f 0x0098000000000000 1 0
```

The hex string is the enable key; it must match the key configured in the
firmware, or the board refuses. `0x0098...` is the trigger code (`0x0098` is the
DEM cluster ID). General Diagnostics is on endpoint 0, hence the final `0`.

Expected: no error.

### Test 3: A valid power adjustment

```
chip-tool deviceenergymanagement power-adjust-request 6000000 30 0 1 1
```

Arguments: power in milliwatts (6000000 mW = 6 kW), duration in seconds, and the
cause (`AdjustmentCauseEnum`).

Expected: success. About 30 seconds later the adjustment ends. While it is
active, `esastate` changes; it goes back to `1` (Online) afterwards.

### Test 4: An invalid power adjustment

```
chip-tool deviceenergymanagement power-adjust-request 31000000 30 0 1 1
```

31000000 mW = 31 kW, above the 30 kW limit used in these tests.

Expected: `Status=0x87` (`CONSTRAINT_ERROR`). A power below 5 kW, a duration
below 10 s, or a duration above 60 s are refused in the same way.

### Test 5: Cancel an active adjustment

```
chip-tool deviceenergymanagement power-adjust-request 6000000 30 0 1 1
chip-tool deviceenergymanagement cancel-power-adjust-request 1 1
```

Expected: the second command succeeds and the adjustment stops. Cancel with
nothing active should return `Status=0xCB` (`INVALID_IN_STATE`).

### Test 6: Clean up

```
chip-tool generaldiagnostics test-event-trigger hex:000102030405060708090a0b0c0d0e0f 0x0098000000000001 1 0
```

The trigger ending in `...0001` clears the capability that Test 2 set.

## Automated testing

The SDK ships Python test scripts for all four clusters (21 tests). They use the
Python controller (`ChipDeviceCtrl`) and the Mobly test framework, and they are
the same scripts the SDK runs for certification. Full reference:
[docs/testing/python.md](../../../../docs/testing/python.md).

The Python controller and chip-tool do **not** share a fabric, so the Python
tests need to commission the board themselves. Factory reset the board first if
chip-tool commissioned it.

### Prerequisites

Complete [Building](#building) and [Programming](#programming) first. Then build
the Python controller and create a virtual environment (once):

```
cd {matter-root}
source ./scripts/activate.sh
./scripts/build_python.sh -i out/python_env
source out/python_env/bin/activate
```

Use `./scripts/bootstrap.sh` instead of `activate.sh` the very first time. Run
`source out/python_env/bin/activate` in every new terminal before running tests.

### Run the first test (commissions the board)

```
cd {matter-root}
python3 src/python_testing/TC_DEM_2_1.py \
  --commissioning-method ble-wifi \
  --discriminator 3840 \
  --passcode 20202021 \
  --wifi-ssid "<wifi_ssid>" \
  --wifi-passphrase "<wifi_password>" \
  --storage-path admin_storage.json \
  --endpoint 1 \
  --hex-arg enableKey:000102030405060708090a0b0c0d0e0f
```

`--endpoint 1` selects the endpoint that hosts the energy clusters. The enable
key is the same as in Manual testing, Test 2.

### Run any other test (board already commissioned)

Drop the commissioning options and reuse the same storage file:

```
python3 src/python_testing/TC_EEVSE_2_2.py \
  --storage-path admin_storage.json \
  --endpoint 1 \
  --hex-arg enableKey:000102030405060708090a0b0c0d0e0f
```

Replace the script name to run a different test. The `--hex-arg` option is only
needed by tests that use test event triggers.

### Available tests

| Cluster | Scripts | Count |
| ------- | ------- | ----- |
| Device Energy Management (`0x98`) | `TC_DEM_2_1.py` to `TC_DEM_2_10.py` | 10 |
| Energy EVSE (`0x99`) | `TC_EEVSE_2_2.py` to `TC_EEVSE_2_10.py` | 9 |
| Energy EVSE Mode (`0x9D`) | `TC_EEVSEM_1_2.py` | 1 |
| Device Energy Management Mode (`0x9F`) | `TC_DEMM_1_2.py` | 1 |

All scripts are in `src/python_testing/`.

### Reading the result

-   Exit code `0`: the test passed. Exit code `1`: at least one step failed.
-   A failed step prints the step number and the reason. Check the board serial
    log for the same moment to see why the board answered that way.
-   Reset the board (reset button or power cycle, not a factory reset) between
    tests. A test can leave state behind (for example `SupplyState` still
    enabled), which makes the next test fail at its first check. A plain reset
    keeps the commissioning, so `admin_storage.json` still works.

## Troubleshooting

| Symptom | Likely cause and fix |
| ------- | -------------------- |
| `chip-tool: No such file or directory` | chip-tool is not built, or you are not in `{matter-root}`. Build it (see [Building](#building)). |
| Commissioning fails or times out | The 300 s window may have closed: reset the board. Use a 2.4 GHz network. Check the board log. |
| Python test cannot find the device | chip-tool and the Python controller use different fabrics. Factory reset the board (long press `BTN-1`) and let the Python test commission it. |
| `ModuleNotFoundError: No module named 'matter'` | The Python virtual environment is not active. Run `source out/python_env/bin/activate`. |
| `Status=0x1` (`FAILURE`) on a valid power adjustment, and the board log shows `Unable to get time: bf` | The board clock is not yet synced. Wait 30-60 s after boot for SNTP, or flash a fresh build. If it never syncs, check that the build has `chip_cc35xx_enable_sntp=true` (see `out/debug/args.gn`). |
| `Status=0x87` where a pass was expected | The value is outside the board's limits (these tests use 5-30 kW and 10-60 s). Check the arguments. |
| `Status=0x87` on a valid value | The capability trigger (Manual testing, Test 2) was not sent. Send it, then retry. |
| `Status=0xCB` where a pass was expected | The board is in a state that does not allow the command, for example an adjustment is already active. Cancel it or reset the board. |
| Every step times out | The board is off the network. Check the board log, and that the PC and the board share the same Wi-Fi network. |

## Over-The-Air (OTA) updates

See the [CC35XX OTA Update Guide][ota-guide].

## TI Support

For technical support, please consider creating a post on TI's [E2E forum][e2e].
Additionally, we welcome any feedback.

[matter]: https://csa-iot.org/all-solutions/matter/
[getting-started]: ../../../../docs/platforms/ti/cc35xx_getting_started.md
[ota-guide]: ../../../../docs/platforms/ti/cc35xx_ota_update_guide.md
[e2e]: https://e2e.ti.com/support/wireless-connectivity/wi-fi-group/wifi/f/wi-fi-forum
