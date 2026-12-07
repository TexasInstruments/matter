/*
 *
 *    Copyright (c) 2026 Project CHIP Authors
 *    All rights reserved.
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */

#include "UtilityMeter.h"

#include <app/clusters/commodity-tariff-server/CommodityTariffTestEventTriggerHandler.h>
#include <lib/support/CHIPMem.h>
#include <lib/support/CodeUtils.h>
#include <lib/support/logging/CHIPLogging.h>
#include <platform/CHIPDeviceLayer.h>

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;

namespace {

constexpr EndpointId kUtilityMeterEndpoint = 1;
constexpr uint32_t kUpdatePeriod_ms        = 5000;
constexpr uint32_t kSecondsPer4h           = 4 * 3600;
constexpr uint32_t kSecondsPer24h          = 24 * 3600;

// Vendor test event triggers that start and stop a simulated load, as a
// replacement for the buttons. The upper 16 bits use the Matter test vendor ID.
enum class LoadTrigger : uint64_t
{
    kGridImportOn  = 0xFFF1'0000'0000'0010,
    kGridImportOff = 0xFFF1'0000'0000'0011,
    kGridExportOn  = 0xFFF1'0000'0000'0020,
    kGridExportOff = 0xFFF1'0000'0000'0021,
    kEvChargingOn  = 0xFFF1'0000'0000'0030,
    kEvChargingOff = 0xFFF1'0000'0000'0031,
};

// PowerSource namespace (0x0F) tags
constexpr uint8_t kTagGrid = 0x01;
constexpr uint8_t kTagEV   = 0x04;

// One row per meter endpoint
const MeterPoint::Config kMeterConfigs[] = {
    { .endpointId     = 2,
      .name           = "Grid import",
      .flow           = MeterPoint::Flow::kImport,
      .powerSourceTag = kTagGrid,
      .ratedPower_mW  = 1'000'000,
      .tariff         = DemoTariffs::kImport },
    { .endpointId     = 4,
      .name           = "Grid export",
      .flow           = MeterPoint::Flow::kExport,
      .powerSourceTag = kTagGrid,
      .ratedPower_mW  = 3'000'000,
      .tariff         = DemoTariffs::kExport },
    { .endpointId     = 6,
      .name           = "EV charging",
      .flow           = MeterPoint::Flow::kImport,
      .powerSourceTag = kTagEV,
      .ratedPower_mW  = 7'200'000,
      .tariff         = DemoTariffs::kEv },
};

static_assert(MATTER_ARRAY_SIZE(kMeterConfigs) == static_cast<size_t>(UtilityMeter::MeterId::kCount));

} // namespace

UtilityMeter & UtilityMeter::Instance()
{
    // Heap-allocated to keep the meter state out of the TCM .bss
    static UtilityMeter * sInstance = chip::Platform::New<UtilityMeter>();
    VerifyOrDie(sInstance != nullptr);
    return *sInstance;
}

UtilityMeter::UtilityMeter() :
    mMeterIdentification(kUtilityMeterEndpoint, BitMask<MeterIdentification::Feature>()),
    mMeters{ MeterPoint(kMeterConfigs[0]), MeterPoint(kMeterConfigs[1]), MeterPoint(kMeterConfigs[2]) }
{}

CHIP_ERROR UtilityMeter::Init()
{
    ReturnErrorOnFailure(mMeterIdentification.Init());
    ReturnErrorOnFailure(mMeterIdentification.SetMeterType(DataModel::MakeNullable(MeterIdentification::MeterTypeEnum::kUtility)));
    ReturnErrorOnFailure(mMeterIdentification.SetPointOfDelivery(DataModel::MakeNullable("DEMO-POD-0001"_span)));
    ReturnErrorOnFailure(mMeterIdentification.SetMeterSerialNumber(DataModel::MakeNullable("TI-CC35XX-0001"_span)));

    for (MeterPoint & meter : mMeters)
    {
        CHIP_ERROR err = meter.Init();
        VerifyOrReturnError(err == CHIP_NO_ERROR, err,
                            ChipLogError(AppServer, "%s: init failed: %" CHIP_ERROR_FORMAT, meter.Name(), err.Format()));
    }

    return DeviceLayer::SystemLayer().StartTimer(System::Clock::Milliseconds32(kUpdatePeriod_ms), OnUpdateTimer, this);
}

void UtilityMeter::Toggle(MeterId aMeter)
{
    SetLoad(aMeter, !mMeters[static_cast<size_t>(aMeter)].IsRunning());
}

bool UtilityMeter::AnyRunning() const
{
    for (const MeterPoint & meter : mMeters)
    {
        if (meter.IsRunning())
        {
            return true;
        }
    }
    return false;
}

void UtilityMeter::OnUpdateTimer(System::Layer * aLayer, void * aContext)
{
    auto * self = static_cast<UtilityMeter *>(aContext);
    for (MeterPoint & meter : self->mMeters)
    {
        meter.Update(kUpdatePeriod_ms);
    }
    LogErrorOnFailure(aLayer->StartTimer(System::Clock::Milliseconds32(kUpdatePeriod_ms), OnUpdateTimer, self));
}

/*
 * Moves the real-time clock forward and re-evaluates every tariff. Unlike a
 * mock clock this keeps the monotonic clock, and so all Matter timers, running.
 * The shift applies to the whole device, so all meters move together.
 */
void UtilityMeter::ShiftClock(uint32_t aSeconds)
{
    System::Clock::Milliseconds64 now;
    if (System::SystemClock().GetClock_RealTimeMS(now) != CHIP_NO_ERROR)
    {
        ChipLogError(AppServer, "Time shift ignored: set the time with SetUTCTime first");
        return;
    }

    LogErrorOnFailure(System::SystemClock().SetClock_RealTime(now + System::Clock::Seconds32(aSeconds)));
    ChipLogProgress(AppServer, "Clock shifted forward by %" PRIu32 " s", aSeconds);

    for (MeterPoint & meter : mMeters)
    {
        meter.SyncTariffTime();
    }
}

void UtilityMeter::SetLoad(MeterId aMeter, bool aRunning)
{
    MeterPoint & meter = mMeters[static_cast<size_t>(aMeter)];
    meter.SetRunning(aRunning);
    ChipLogProgress(AppServer, "%s: %s", meter.Name(), aRunning ? "on" : "off");

    if (mLoadChangedCallback != nullptr)
    {
        mLoadChangedCallback(AnyRunning());
    }
}

CHIP_ERROR UtilityMeter::HandleEventTrigger(uint64_t eventTrigger)
{
    switch (static_cast<LoadTrigger>(clearEndpointInEventTrigger(eventTrigger)))
    {
    case LoadTrigger::kGridImportOn:
        SetLoad(MeterId::kGridImport, true);
        return CHIP_NO_ERROR;
    case LoadTrigger::kGridImportOff:
        SetLoad(MeterId::kGridImport, false);
        return CHIP_NO_ERROR;
    case LoadTrigger::kGridExportOn:
        SetLoad(MeterId::kGridExport, true);
        return CHIP_NO_ERROR;
    case LoadTrigger::kGridExportOff:
        SetLoad(MeterId::kGridExport, false);
        return CHIP_NO_ERROR;
    case LoadTrigger::kEvChargingOn:
        SetLoad(MeterId::kEvCharging, true);
        return CHIP_NO_ERROR;
    case LoadTrigger::kEvChargingOff:
        SetLoad(MeterId::kEvCharging, false);
        return CHIP_NO_ERROR;
    default:
        break;
    }

    switch (static_cast<CommodityTariffTrigger>(clearEndpointInEventTrigger(eventTrigger)))
    {
    case CommodityTariffTrigger::kTimeShift4h:
        ShiftClock(kSecondsPer4h);
        return CHIP_NO_ERROR;
    case CommodityTariffTrigger::kTimeShift24h:
        ShiftClock(kSecondsPer24h);
        return CHIP_NO_ERROR;
    default:
        return CHIP_ERROR_INVALID_ARGUMENT;
    }
}
