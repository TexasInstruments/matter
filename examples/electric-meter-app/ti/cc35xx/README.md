# Matter Electric Utility Meter Example Application

An example application showing the use of [Matter][matter] energy clusters on the
Texas Instruments CC35XX family of Wireless MCUs.

## Outline

-   [Matter Electric Utility Meter Example Application](#matter-electric-utility-meter-example-application)
    -   [Introduction](#introduction)
    -   [Device Layout](#device-layout)
    -   [Device UI](#device-ui)
    -   [Prerequisites](#prerequisites)
    -   [Building](#building)
        -   [Preparation](#preparation)
        -   [Compilation](#compilation)
    -   [Programming](#programming)
    -   [Viewing Logging Output](#viewing-logging-output)
    -   [Running the Example](#running-the-example)
        -   [Step 1: Commission the Device](#step-1-commission-the-device)
        -   [Step 2: Set the Time](#step-2-set-the-time)
        -   [Step 3: Read the Meter Identity](#step-3-read-the-meter-identity)
        -   [Step 4: Read the Tariff and Price](#step-4-read-the-tariff-and-price)
        -   [Step 5: Start a Load and Read Power and Energy](#step-5-start-a-load-and-read-power-and-energy)
        -   [Step 6: Check the Other Meters](#step-6-check-the-other-meters)
        -   [Step 7: Subscribe to Live Power](#step-7-subscribe-to-live-power)
        -   [Step 8: Change the Tariff Slot](#step-8-change-the-tariff-slot)
    -   [Adapting the Example to a Product](#adapting-the-example-to-a-product)
    -   [TI Support](#ti-support)

---

## Introduction

The CC35XX electric utility meter example turns a LaunchPad into a simulated
electric utility meter with three meters. It shows the Matter metering clusters
working together on one device: meter identity, power and energy measurement,
tariffs, price and metered energy per tariff rate.

The readings are simulated. The example is intended as a starting point for a
product: replace the simulated load with a driver for the real metering chip and
keep the rest.

| Capability                        | Cluster                      |
| --------------------------------- | ---------------------------- |
| Utility account and meter identity | Meter Identification         |
| Live power, voltage, current      | Electrical Power Measurement |
| Cumulative and periodic energy    | Electrical Energy Measurement |
| Rates, day and time-slot selection | Commodity Tariff             |
| Price that follows the active rate | Commodity Price              |
| Energy billed per rate            | Commodity Metering           |
| Wall-clock time for tariffs       | Time Synchronization         |

## Device Layout

| Endpoint | Role                                  | Simulated load |
| -------- | ------------------------------------- | -------------- |
| 0        | Root node, Time Synchronization       | -              |
| 1        | Electrical utility meter, Meter Identification, Identify | - |
| 2        | Grid import meter                     | 1 kW           |
| 4        | Grid export meter                     | 3 kW           |
| 6        | EV charging meter                     | 7.2 kW         |

Endpoints 2, 4 and 6 are children of endpoint 1 and each carry Electrical Power
Measurement, Electrical Energy Measurement, Power Topology, Commodity Tariff,
Commodity Price and Commodity Metering. Endpoints 3, 5 and 7 are not used.

Each meter has its own demo tariff, all from one demo contract (same provider and
currency). Times are UTC.

| Meter         | Rates                                               |
| ------------- | --------------------------------------------------- |
| Grid import   | Peak 16:00-20:00, off-peak otherwise                |
| Grid export   | One flat feed-in rate                               |
| EV charging   | Off-peak 23:00-07:00 (crosses midnight), peak otherwise |

## Device UI

| Action                                            | Functionality                              |
| ------------------------------------------------- | ------------------------------------------ |
| Left Button (`BTN-1`) Press (less than 1000 ms)   | Grid import load on/off (endpoint 2)       |
| Right Button (`BTN-2`) Press (less than 1000 ms)  | EV charging load on/off (endpoint 6)       |
| Right Button (`BTN-2`) Long Press (1000 ms)       | Grid export on/off (endpoint 4)            |
| Left Button (`BTN-1`) Long Press (1000 ms)        | Factory reset                              |
| Red LED Blinking State                            | Device is not commissioned                 |
| Red LED Off State                                 | Device is commissioned                     |
| Blue LED On State                                 | At least one simulated load is running     |
| Green LED Blinking State                          | Identify Trigger Effect in progress        |
| Green LED Off State                               | No Identify Trigger Effect in progress     |

Every 5 seconds each meter updates its power, energy, price and metered
quantity. A stopped meter reports 0 W and its energy totals stop growing. Energy
totals restart at zero after a reboot.

## Prerequisites

**Hardware:**
- LP-EM-CC35X1 Rev A LaunchPad
- XDS110 Programmer/Debugger

**Software:**
- SimpleLink Wi-Fi SDK `10.30.00.18`
- SysConfig `1.29.2`
- SimpleLink Wi-Fi Toolbox `4.4.14`

## Building

### Preparation

Before building, complete the one-time environment setup in the
[CC35XX Matter Getting Started Guide][getting-started]. This covers installing
build dependencies, cloning the repository, checking out submodules, building
the SimpleLink Wi-Fi SDK library archives and bootstrapping the build
environment.

### Compilation

It is necessary to activate the environment in every new shell. Then run GN and
Ninja to build the executable.

-   Activate the build environment with the repository activate script.

    ```
    $ cd {matter-root}
    $ source ./scripts/activate.sh

    ```

-   Run the build to produce the electric meter application binary. By default
    on Linux, SysConfig and SimpleLink Wi-Fi Toolbox are located in a ti
    folder in the user's home directory. You must provide the absolute path to
    these tools.

    ```
    $ cd {matter-root}/examples/electric-meter-app/ti/cc35xx
    $ gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.29.2\" ti_simplelink_wifi_toolbox_root=\"$HOME/ti/simplelink_wifi_toolbox_lin_4_4_14\""
    $ ninja -C out/debug

    ```

    Optional: add build arguments such as `matter_software_ver`,
    `matter_software_ver_str` or `target_defines=["TI_ATTESTATION_CREDENTIALS=1"]`
    to the `--args` string, as for the lighting example.

**Note:** if a change fails to link with `region 'TCM_DRAM_NON_SECURE' overflowed`,
move more data from TCM to DRAM in `src/platform/ti/cc35xx/cc35xx_freertos.lds`.

## Programming

Program the built image onto the LaunchPad with the SimpleLink Wi-Fi Toolbox.
Run the `bind_device` command once after every fresh build, then the programming
command, as described in [Program the Board](../../../../docs/platforms/ti/cc35xx_getting_started.md#5-program-the-board) in the
[CC35XX Getting Started Guide][getting-started]. Use `electric-meter-app` as the
example name.

For debugging with Code Composer Studio, see the
[lighting example README](../../../lighting-app/ti/cc35xx/README.md#code-composer-studio).

## Viewing Logging Output

By default the log output is sent to the Application/User UART. Open a terminal
emulator to that port with the following options:

| Parameter    | Value    |
| ------------ | -------- |
| Speed (baud) | `115200` |
| Data bits    | `8`      |
| Stop bits    | `1`      |
| Parity       | `None`   |
| Flow control | `None`   |

While a load is running, the log can show this message every few seconds:

```
Dropped 1 event from buffer with priority 1 and event number 0x... due to overflow
```

It is informational. The Electrical Energy Measurement cluster generates
`CumulativeEnergyMeasured` and `PeriodicEnergyMeasured` events (Info priority)
for each meter point every 5 seconds, and the 1024 byte Info event buffer wraps,
so the oldest events are overwritten. Attributes and subscriptions are not
affected. Only a client that reads old events later can miss them. The buffer
cannot be enlarged further on this device, 2048 bytes does not fit in RAM.

## Running the Example

The steps below use `chip-tool`. Set it up by following the **Build the CHIP
TOOL project** section in the [Matter Fabric Formation][matter-fabric-formation]
guide. The steps use node ID 1. Run them in order: steps 4 to 8 need the time
from step 2.

Each command is followed by its expected output. The chip-tool output is
trimmed to the lines that carry the value. Timestamps, energy totals, IP
addresses, mDNS instance names and subscription IDs differ on every run.

The test event triggers in steps 5 to 8 use the enable key
`00112233445566778899aabbccddeeff`.

### Step 1: Commission the Device

Commission the device onto the Matter network over BLE. The red LED stops
blinking when commissioning completes.

```
./chip-tool pairing ble-wifi 1 <wifi_ssid> <wifi_pwd> 20202021 3840
```

**Expected output (chip-tool):**

```
[CTL] Received CommissioningComplete response, errorCode=0
[CTL] Successfully finished commissioning step 'SendComplete'
```

**Expected output (device log):**

```
Commissioning completed successfully
status_callback==UP, local interface IP is 192.168.0.157
ConnectivityManagerImpl::OnIpAcquired() : Start DNS Server
SNTP: starting client, server 0=DHCP (if any), server 1=pool.ntp.org
Advertise operational node 78545E881DE5D6CE-0000000000000001
mDNS service published: _matter._tcp
```

### Step 2: Set the Time

Tariffs need the current UTC time. The Matter controller (chip-tool) sets it
during commissioning. The device does not keep it across a reset or power cycle,
so after that it gets the time over SNTP once it joins Wi-Fi, from the
DHCP-provided NTP server if there is one and otherwise from `pool.ntp.org`.
Until the time is set, the device log shows
`Unable to get current time - err:bf`, the current-day and current-slot
attributes of Commodity Tariff stay empty and Commodity Price has no current
price.

Without internet access SNTP never gets a reply: the log shows only
`SNTP: starting client`. Send the time to the Time Synchronization cluster on
endpoint 0 instead. The value is in microseconds since 2000-01-01 UTC. The
example below is 2026-12-01 12:00:00 UTC, and the expected output in the later
steps assumes this time.

```
./chip-tool timesynchronization set-utctime 849441600000000 4 1 0
./chip-tool timesynchronization read utctime 1 0
```

**Expected output:**

```
[TOO]   UTCTime: 849441623648000
```

### Step 3: Read the Meter Identity

```
./chip-tool meteridentification read meter-type 1 1
./chip-tool meteridentification read meter-serial-number 1 1
./chip-tool meteridentification read point-of-delivery 1 1
```

**Expected output:**

```
[TOO]   MeterType: 0
[TOO]   MeterSerialNumber: TI-CC35XX-0001
[TOO]   PointOfDelivery: DEMO-POD-0001
```

### Step 4: Read the Tariff and Price

Read the tariff and price of the grid import meter on endpoint 2:

```
./chip-tool commoditytariff read tariff-info 1 2
./chip-tool commoditytariff read current-tariff-components 1 2
./chip-tool commodityprice read current-price 1 2
```

**Expected output:**

```
[TOO]   TariffInfo: {
[TOO]     TariffLabel: Grid import
[TOO]     ProviderName: Demo Utility
[TOO]     Currency: {
[TOO]       Currency: 840
[TOO]       DecimalPoints: 5
[TOO]      }
[TOO]     BlockMode: 0
[TOO]    }

[TOO]   CurrentTariffComponents: 1 entries
[TOO]     [1]: {
[TOO]       TariffComponentID: 1
[TOO]       Price: {
[TOO]         PriceType: 0
[TOO]         Price: 15000
[TOO]        }
[TOO]       Threshold: null
[TOO]       Label: Off-peak
[TOO]      }

[TOO]   CurrentPrice: {
[TOO]     PeriodStart: 849441601
[TOO]     PeriodEnd: null
[TOO]     Price: 15000
[TOO]    }
```

Prices use currency 840 (USD) with 5 decimal places, so 15000 is 0.15 USD per
kWh. `PeriodStart` is the time the current rate began, in seconds since
2000-01-01 UTC. It keeps the time the price was first set, so after you change
the time with `set-utctime` it can differ from `UTCTime` until the rate
changes.

Repeat the reads for the other meters by changing the endpoint at the end of
each command. At 12:00 UTC:

| Endpoint | `TariffLabel` | Current component (`TariffComponentID`, `Label`) | `Price` |
| -------- | ------------- | ------------------------------------------------ | ------- |
| 2        | Grid import   | 1, `Off-peak`                                    | 15000   |
| 4        | Grid export   | 1, `Feed-in`                                     | 8000    |
| 6        | EV charging   | 2, `EV peak`                                     | 30000   |

### Step 5: Start a Load and Read Power and Energy

Each meter has a simulated load that is off at start-up. Start it with a test
event trigger or with the buttons listed in [Device UI](#device-ui). The Blue
LED is on while any load runs.

| Meter (endpoint) | Trigger on           | Trigger off          |
| ---------------- | -------------------- | -------------------- |
| Grid import (2)  | `0xFFF1000000000010` | `0xFFF1000000000011` |
| Grid export (4)  | `0xFFF1000000000020` | `0xFFF1000000000021` |
| EV charging (6)  | `0xFFF1000000000030` | `0xFFF1000000000031` |

Start the grid import load:

```
./chip-tool generaldiagnostics test-event-trigger hex:00112233445566778899aabbccddeeff 0xFFF1000000000010 1 0
```

**Expected output (chip-tool):**

```
[DMG] 					status = 0x00 (SUCCESS),
```

**Expected output (device log):**

```
Saw TestEventTrigger: FFF1000000000010
Grid import: on
```

Wait a few seconds, then read power and energy on endpoint 2:

```
./chip-tool electricalpowermeasurement read active-power 1 2
./chip-tool electricalenergymeasurement read cumulative-energy-imported 1 2
./chip-tool commoditymetering read metered-quantity 1 2
```

**Expected output:**

```
[TOO]   ActivePower: 1000000

[TOO]   CumulativeEnergyImported: {
[TOO]     Energy: 4166
[TOO]     EndTimestamp: 849441752
[TOO]     EndSystime: 209971
[TOO]    }

[TOO]   MeteredQuantity: 2 entries
[TOO]     [1]: {
[TOO]       TariffComponentIDs: 1 entries
[TOO]         [1]: 1
[TOO]       Quantity: 5555
[TOO]      }
[TOO]     [2]: {
[TOO]       TariffComponentIDs: 1 entries
[TOO]         [1]: 2
[TOO]       Quantity: 0
[TOO]      }
```

Power is in mW and energy in mWh. `MeteredQuantity` splits the energy by tariff
rate. It has one entry per rate in the meter's tariff: `TariffComponentIDs`
names the rate (the same ID as `TariffComponentID` in step 4) and `Quantity` is
the energy in mWh metered while that rate was active. Grid import has two
entries, 1 for off-peak and 2 for peak. All energy so far ran at 12:00 UTC, so
it is all in entry 1. After step 8 new energy goes to entry 2.

Stop the load with the off trigger `0xFFF1000000000011`. The device logs
`Grid import: off`, `ActivePower` reads 0 and the energy totals stop
growing.

### Step 6: Check the Other Meters

Repeat step 5 on the other two meters with their triggers from the table and
their endpoint at the end of each read. The device logs `EV charging: on` and
`Grid export: on`.

-   **EV charging (endpoint 6):** `ActivePower: 7200000` and about 10000 mWh
    every 5 seconds. `MeteredQuantity` has two entries, 1 for EV off-peak
    and 2 for EV peak. At 12:00 UTC the energy goes to entry 2.
-   **Grid export (endpoint 4):** exported power is negative,
    `ActivePower: -3000000`. Read `cumulative-energy-exported` instead of
    `cumulative-energy-imported`; it grows by about 4167 mWh every 5 seconds.
    `MeteredQuantity` has one entry, 1 for feed-in. This meter has no
    imported energy, so `read cumulative-energy-imported 1 4` returns
    `General error: 0x86 (UNSUPPORTED_ATTRIBUTE)`.

### Step 7: Subscribe to Live Power

A subscription reports each change without polling. Run the subscription and the
triggers in one `chip-tool` interactive session.

```
./chip-tool interactive start
>>> electricalpowermeasurement subscribe active-power 1 10 1 2
>>> generaldiagnostics test-event-trigger hex:00112233445566778899aabbccddeeff 0xFFF1000000000010 1 0
```

**Expected output:**

```
[TOO]   ActivePower: 0
[DMG] Subscription established in 113ms with SubscriptionID = 0xf29a7ade MinInterval = 1s MaxInterval = 10s Peer = 01:0000000000000001
[DMG] 					status = 0x00 (SUCCESS),
[TOO]   ActivePower: 1000000
```

Do not send the triggers from a second `chip-tool` process. Both processes use
the same controller node ID, so the device moves the subscription to the
newest session. That session closes when the one-shot command exits, and the
subscription times out.

### Step 8: Change the Tariff Slot

To watch a rate change without waiting, send the 4-hour time-shift test event
trigger. The shift applies to the whole device, so all three meters move
together. Use it for demonstrations only. Trigger `0x0700000000000002` shifts
24 hours instead.

```
./chip-tool generaldiagnostics test-event-trigger hex:00112233445566778899aabbccddeeff 0x0700000000000003 1 0
```

**Expected output (device log):**

```
Saw TestEventTrigger: 0700000000000003
Clock shifted forward by 14400 s
Grid import: rate 'Peak'
```

Read the tariff and price on endpoint 2 again:

```
./chip-tool commoditytariff read current-tariff-components 1 2
./chip-tool commoditytariff read current-day-entry 1 2
./chip-tool commodityprice read current-price 1 2
```

**Expected output:**

```
[TOO]   CurrentTariffComponents: 1 entries
[TOO]     [1]: {
[TOO]       TariffComponentID: 2
[TOO]       Price: {
[TOO]         PriceType: 0
[TOO]         Price: 35000
[TOO]        }
[TOO]       Threshold: null
[TOO]       Label: Peak
[TOO]      }

[TOO]   CurrentDayEntry: {
[TOO]     DayEntryID: 11
[TOO]     StartTime: 960
[TOO]     Duration: 240
[TOO]    }

[TOO]   CurrentPrice: {
[TOO]     PeriodStart: 849456295
[TOO]     PeriodEnd: null
[TOO]     Price: 35000
[TOO]    }
```

`StartTime` and `Duration` are in minutes: the peak slot starts at 16:00 and
lasts 4 hours.

## Adapting the Example to a Product

The application is split so that a product changes few files:

```
examples/electric-meter-app/
  electric-meter-common/     Board-independent meter logic
  ti/cc35xx/                 CC35XX start-up, buttons, LEDs and build files
  ti/cc35xx/data_model/      CC35XX Wi-Fi data model (.zap and .matter)
```

-   **Real readings:** replace `SimulatedLoad` in `electric-meter-common` with a
    driver for the metering chip. It supplies power, voltage, current and energy
    to the same cluster interfaces.
-   **Tariffs:** replace the tables in `DemoTariffs.h` with data from the
    utility, or load them over the network.
-   **A new meter:** add one row in `UtilityMeter.cpp`, one endpoint in
    `ti/cc35xx/data_model/electric-meter-app.zap` and one tariff table.
    Regenerate the `.matter` file with `scripts/tools/zap/generate.py`.
-   **Another board:** add a new platform folder next to `ti/cc35xx` with its own
    start-up, build files and data model, and reuse `electric-meter-common`
    unchanged.

## TI Support

For technical support, please consider creating a post on TI's [E2E forum][e2e].
Additionally, we welcome any feedback.

[matter]: https://csa-iot.org/all-solutions/matter/
[e2e]: https://e2e.ti.com/support/wireless-connectivity/wi-fi-group/wifi/f/wi-fi-forum
[getting-started]: ../../../../docs/platforms/ti/cc35xx_getting_started.md
[matter-fabric-formation]: https://dev.ti.com/tirex/explore/node?isTheia=false&node=A__AaOmgef6GwJcKObNX9npTQ__com.ti.SIMPLELINK_ACADEMY_CC13XX_CC26XX_SDK__AfkT0vQ__LATEST
