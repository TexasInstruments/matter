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

#include "MeterPoint.h"

#include <app/util/attribute-storage.h>
#include <lib/support/CodeUtils.h>
#include <lib/support/logging/CHIPLogging.h>
#include <system/SystemClock.h>

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;

using CommodityTariffAttrTypeEnum = CommodityTariff::CommodityTariffDelegate::CommodityTariffAttrTypeEnum;
using SemanticTag                 = Descriptor::Structs::SemanticTagStruct::Type;

namespace {

// Semantic tag namespaces and tags, see the Matter namespaces specification
constexpr uint8_t kNamespaceElectricalMeasurement = 0x0A;
constexpr uint8_t kTagAC                          = 0x01;
constexpr uint8_t kNamespaceCommodityChronology   = 0x0B;
constexpr uint8_t kTagCurrent                     = 0x00;
constexpr uint8_t kNamespaceCommodityTariff       = 0x0D;
constexpr uint8_t kTagElectricalEnergy            = 0x00;
constexpr uint8_t kNamespacePowerSource           = 0x0F;
constexpr uint8_t kNamespaceCommodityFlow         = 0x13;
constexpr uint8_t kTagImport                      = 0x00;
constexpr uint8_t kTagExport                      = 0x01;

constexpr uint32_t kDaySeconds = 86400;

// Current time in seconds since the Matter epoch. Returns false, without logging, until the clock is set.
bool GetMatterEpochNow(uint32_t & aNow_s)
{
    System::Clock::Milliseconds64 unused;
    VerifyOrReturnValue(System::SystemClock().GetClock_RealTimeMS(unused) == CHIP_NO_ERROR, false);
    return System::Clock::GetClock_MatterEpochS(aNow_s) == CHIP_NO_ERROR;
}

const ElectricalEnergyMeasurement::Structs::MeasurementAccuracyRangeStruct::Type kEnergyAccuracyRanges[] = {
    { .rangeMin   = 0,
      .rangeMax   = 1'000'000'000'000'000, // 1 million MWh
      .percentMax = MakeOptional(static_cast<Percent100ths>(500)),
      .percentMin = MakeOptional(static_cast<Percent100ths>(50)) }
};

const ElectricalEnergyMeasurement::Structs::MeasurementAccuracyStruct::Type kEnergyAccuracy = {
    .measurementType  = Clusters::detail::MeasurementTypeEnum::kElectricalEnergy,
    .measured         = true,
    .minMeasuredValue = 0,
    .maxMeasuredValue = 1'000'000'000'000'000,
    .accuracyRanges =
        DataModel::List<const ElectricalEnergyMeasurement::Structs::MeasurementAccuracyRangeStruct::Type>(kEnergyAccuracyRanges)
};

} // namespace

MeterPoint::MeterPoint(const Config & config) :
    mConfig(config), mLoad(config.ratedPower_mW), mTariff(config.endpointId, mTariffDelegate, CommodityTariff::Feature::kPricing),
    mPrice(config.endpointId, mPriceDelegate, static_cast<CommodityPrice::Feature>(0)), mMetering(config.endpointId)
{}

CHIP_ERROR MeterPoint::Init()
{
    VerifyOrReturnError(mConfig.tariff.rates.size() <= kMaxRates, CHIP_ERROR_INVALID_ARGUMENT);
    VerifyOrReturnError(mConfig.tariff.slots.size() <= kMaxSlots, CHIP_ERROR_INVALID_ARGUMENT);

    ReturnErrorOnFailure(InitSensor());
    ReturnErrorOnFailure(mTariff.Init());
    ReturnErrorOnFailure(LoadTariff());
    ReturnErrorOnFailure(InitPriceAndMetering());
    SetTagList();

    // Publish an initial 0 W reading and the price for the current slot
    Update(0);
    return CHIP_NO_ERROR;
}

CHIP_ERROR MeterPoint::InitSensor()
{
    using EemFeature = ElectricalEnergyMeasurement::Feature;

    ElectricalSensorManager::EpmConfig epmConfig{
        .features =
            BitMask<ElectricalPowerMeasurement::Feature, uint32_t>(ElectricalPowerMeasurement::Feature::kAlternatingCurrent),
        .optionalAttributes = BitMask<ElectricalPowerMeasurement::OptionalAttributes, uint32_t>(
            ElectricalPowerMeasurement::OptionalAttributes::kOptionalAttributeVoltage,
            ElectricalPowerMeasurement::OptionalAttributes::kOptionalAttributeActiveCurrent),
    };

    ElectricalSensorManager::EemConfig eemConfig{
        .features =
            BitMask<EemFeature, uint32_t>(mConfig.flow == Flow::kImport ? EemFeature::kImportedEnergy : EemFeature::kExportedEnergy,
                                          EemFeature::kCumulativeEnergy, EemFeature::kPeriodicEnergy),
        .optionalAttributes = ElectricalEnergyMeasurement::ElectricalEnergyMeasurementCluster::OptionalAttributesSet(),
        .accuracyStruct     = kEnergyAccuracy,
    };

    ElectricalSensorManager::PtConfig ptConfig{
        .features = BitMask<PowerTopology::Feature, uint32_t>(PowerTopology::Feature::kNodeTopology),
    };

    return mSensor.Init(mConfig.endpointId, epmConfig, eemConfig, ptConfig);
}

CHIP_ERROR MeterPoint::LoadTariff()
{
    using namespace CommodityTariff::Structs;

    const DemoTariffs::Tariff & tariff = mConfig.tariff;

    // The tariff server deep-copies every value, so stack storage is enough here
    TariffComponentStruct::Type components[kMaxRates];
    TariffPriceStruct::Type prices[kMaxRates];
    TariffPeriodStruct::Type periods[kMaxRates];
    uint32_t componentIds[kMaxRates];
    uint32_t periodDayEntryIds[kMaxRates][kMaxSlots];
    size_t periodDayEntryCount[kMaxRates] = {};

    DayEntryStruct::Type dayEntries[kMaxSlots];
    uint32_t dayEntryIds[kMaxSlots];

    for (size_t i = 0; i < tariff.rates.size(); i++)
    {
        const DemoTariffs::Rate & rate  = tariff.rates[i];
        prices[i]                       = { .priceType  = Globals::TariffPriceTypeEnum::kStandard,
                                            .price      = MakeOptional(rate.pricePerKWh),
                                            .priceLevel = NullOptional };
        components[i]                   = {};
        components[i].tariffComponentID = rate.componentId;
        components[i].price             = MakeOptional(DataModel::MakeNullable(prices[i]));
        components[i].threshold.SetNull();
        components[i].label = MakeOptional(DataModel::MakeNullable(CharSpan::fromCharString(rate.label)));
        componentIds[i]     = rate.componentId;
    }

    for (size_t s = 0; s < tariff.slots.size(); s++)
    {
        const DemoTariffs::Slot & slot = tariff.slots[s];
        dayEntries[s]  = { .dayEntryID = slot.dayEntryId, .startTime = slot.startTime, .duration = MakeOptional(slot.duration) };
        dayEntryIds[s] = slot.dayEntryId;

        for (size_t i = 0; i < tariff.rates.size(); i++)
        {
            if (tariff.rates[i].componentId == slot.componentId)
            {
                periodDayEntryIds[i][periodDayEntryCount[i]++] = slot.dayEntryId;
            }
        }
    }

    for (size_t i = 0; i < tariff.rates.size(); i++)
    {
        periods[i] = { .label              = DataModel::MakeNullable(CharSpan::fromCharString(tariff.rates[i].label)),
                       .dayEntryIDs        = DataModel::List<const uint32_t>(periodDayEntryIds[i], periodDayEntryCount[i]),
                       .tariffComponentIDs = DataModel::List<const uint32_t>(&componentIds[i], 1) };
    }

    DayPatternStruct::Type dayPattern   = { .dayPatternID = 1,
                                            .daysOfWeek   = BitMask<CommodityTariff::DayPatternDayOfWeekBitmap>(0x7F),
                                            .dayEntryIDs  = DataModel::List<const uint32_t>(dayEntryIds, tariff.slots.size()) };
    const uint32_t dayPatternIds[]      = { dayPattern.dayPatternID };
    CalendarPeriodStruct::Type calendar = { .startDate     = DataModel::Nullable<uint32_t>(),
                                            .dayPatternIDs = DataModel::List<const uint32_t>(dayPatternIds) };
    TariffInformationStruct::Type info  = {
        .tariffLabel  = DataModel::MakeNullable(CharSpan::fromCharString(tariff.label)),
        .providerName = DataModel::MakeNullable(CharSpan::fromCharString(DemoTariffs::kProviderName)),
        .currency     = MakeOptional(DataModel::MakeNullable(Globals::Structs::CurrencyStruct::Type{
            .currency = DemoTariffs::kCurrencyCode, .decimalPoints = DemoTariffs::kDecimalPoints })),
        .blockMode    = DataModel::MakeNullable(CommodityTariff::BlockModeEnum::kNoBlock)
    };

    // SetNewValueFromVoid casts back to the attribute type without a check, so each type must match the tariff server exactly
    const DataModel::Nullable<Globals::TariffUnitEnum> tariffUnit(Globals::TariffUnitEnum::kKWh);
    const DataModel::Nullable<uint32_t> startDate(0);
    const DataModel::Nullable<TariffInformationStruct::Type> infoValue(info);
    const DataModel::Nullable<DataModel::List<DayEntryStruct::Type>> dayEntriesValue(
        DataModel::List<DayEntryStruct::Type>(dayEntries, tariff.slots.size()));
    const DataModel::Nullable<DataModel::List<DayPatternStruct::Type>> dayPatternsValue(
        DataModel::List<DayPatternStruct::Type>(&dayPattern, 1));
    const DataModel::Nullable<DataModel::List<TariffComponentStruct::Type>> componentsValue(
        DataModel::List<TariffComponentStruct::Type>(components, tariff.rates.size()));
    const DataModel::Nullable<DataModel::List<TariffPeriodStruct::Type>> periodsValue(
        DataModel::List<TariffPeriodStruct::Type>(periods, tariff.rates.size()));
    const DataModel::Nullable<DataModel::List<CalendarPeriodStruct::Type>> calendarValue(
        DataModel::List<CalendarPeriodStruct::Type>(&calendar, 1));

    ReturnErrorOnFailure(mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kTariffUnit).SetNewValueFromVoid(&tariffUnit));
    ReturnErrorOnFailure(mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kStartDate).SetNewValueFromVoid(&startDate));
    ReturnErrorOnFailure(mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kTariffInfo).SetNewValueFromVoid(&infoValue));
    ReturnErrorOnFailure(
        mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kDayEntries).SetNewValueFromVoid(&dayEntriesValue));
    ReturnErrorOnFailure(
        mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kDayPatterns).SetNewValueFromVoid(&dayPatternsValue));
    ReturnErrorOnFailure(
        mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kTariffComponents).SetNewValueFromVoid(&componentsValue));
    ReturnErrorOnFailure(
        mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kTariffPeriods).SetNewValueFromVoid(&periodsValue));
    ReturnErrorOnFailure(
        mTariffDelegate.GetMgmtObj(CommodityTariffAttrTypeEnum::kCalendarPeriods).SetNewValueFromVoid(&calendarValue));

    uint32_t now_s = 0;
    GetMatterEpochNow(now_s);
    mTariffDelegate.TariffDataUpdate(now_s);

    VerifyOrReturnError(!mTariffDelegate.GetTariffInfo().IsNull(), CHIP_ERROR_INVALID_ARGUMENT,
                        ChipLogError(AppServer, "%s: demo tariff rejected", mConfig.name));
    return CHIP_NO_ERROR;
}

CHIP_ERROR MeterPoint::InitPriceAndMetering()
{
    ReturnErrorOnFailure(mPrice.Init());
    ReturnErrorOnFailure(
        mPrice.SetCurrency({ .currency = DemoTariffs::kCurrencyCode, .decimalPoints = DemoTariffs::kDecimalPoints }));
    ReturnErrorOnFailure(mPrice.SetTariffUnit(Globals::TariffUnitEnum::kKWh));

    ReturnErrorOnFailure(mMetering.Init());
    ReturnErrorOnFailure(mMetering.SetTariffUnit(DataModel::MakeNullable(Globals::TariffUnitEnum::kKWh)));
    return mMetering.SetMaximumMeteredQuantities(DataModel::MakeNullable(static_cast<uint16_t>(mConfig.tariff.rates.size())));
}

void MeterPoint::SetTagList()
{
    const uint8_t flowTag = (mConfig.flow == Flow::kImport) ? kTagImport : kTagExport;

    mTags = { {
        { .namespaceID = kNamespaceElectricalMeasurement, .tag = kTagAC },
        { .namespaceID = kNamespacePowerSource, .tag = mConfig.powerSourceTag },
        { .namespaceID = kNamespaceCommodityFlow, .tag = flowTag },
        { .namespaceID = kNamespaceCommodityChronology, .tag = kTagCurrent },
        { .namespaceID = kNamespaceCommodityTariff, .tag = kTagElectricalEnergy },
    } };
    LogErrorOnFailure(::SetTagList(mConfig.endpointId, Span<const SemanticTag>(mTags.data(), mTags.size())));
}

int MeterPoint::ActiveRateIndex() const
{
    uint32_t now_s = 0;
    VerifyOrReturnValue(GetMatterEpochNow(now_s), -1);

    const auto minutes = static_cast<uint16_t>((now_s % kDaySeconds) / 60);
    for (const DemoTariffs::Slot & slot : mConfig.tariff.slots)
    {
        if (minutes >= slot.startTime && minutes < slot.startTime + slot.duration)
        {
            for (size_t i = 0; i < mConfig.tariff.rates.size(); i++)
            {
                if (mConfig.tariff.rates[i].componentId == slot.componentId)
                {
                    return static_cast<int>(i);
                }
            }
        }
    }
    return -1;
}

void MeterPoint::Update(uint32_t aElapsed_ms)
{
    const SimulatedLoad::Reading reading = mLoad.Sample(aElapsed_ms);

    // Electrical Power Measurement reports exported power and current as negative values
    const int64_t sign = (mConfig.flow == Flow::kImport) ? 1 : -1;
    LogErrorOnFailure(mSensor.SendPowerReading(sign * reading.activePower_mW, reading.voltage_mV, sign * reading.activeCurrent_mA));
    if (mConfig.flow == Flow::kImport)
    {
        mSensor.SetCumulativeEnergyImported(mLoad.CumulativeEnergy_mWh());
        mSensor.SetPeriodicEnergyImported(mLoad.PeriodicEnergy_mWh());
    }
    else
    {
        mSensor.SetCumulativeEnergyExported(mLoad.CumulativeEnergy_mWh());
        mSensor.SetPeriodicEnergyExported(mLoad.PeriodicEnergy_mWh());
    }

    const int rateIndex = ActiveRateIndex();
    UpdatePrice(rateIndex);

    // An idle meter has nothing new to report; skip the energy events and the metering timestamp update
    const bool idle = !mLoad.IsRunning() && mLoad.PeriodicEnergy_mWh() == 0;
    if (idle && mReportedOnce)
    {
        return;
    }
    mReportedOnce = true;

    mSensor.GenerateEEMReport();
    UpdateMetering(rateIndex, mLoad.PeriodicEnergy_mWh());
}

void MeterPoint::SyncTariffTime()
{
    mTariff.TariffTimeAttrsSync();
    UpdatePrice(ActiveRateIndex());
}

void MeterPoint::UpdatePrice(int aRateIndex)
{
    VerifyOrReturn(aRateIndex != mPricedRateIndex);
    mPricedRateIndex = aRateIndex;

    DataModel::Nullable<CommodityPrice::Structs::CommodityPriceStruct::Type> price;
    if (aRateIndex >= 0)
    {
        const DemoTariffs::Rate & rate = mConfig.tariff.rates[static_cast<size_t>(aRateIndex)];
        uint32_t now_s                 = 0;
        GetMatterEpochNow(now_s);

        CommodityPrice::Structs::CommodityPriceStruct::Type value;
        value.periodStart = now_s;
        value.periodEnd.SetNull();
        value.price       = MakeOptional(rate.pricePerKWh);
        value.description = MakeOptional(CharSpan::fromCharString(rate.label));
        price.SetNonNull(value);
        ChipLogProgress(AppServer, "%s: rate '%s'", mConfig.name, rate.label);
    }
    LogErrorOnFailure(mPrice.SetCurrentPrice(price));
}

void MeterPoint::UpdateMetering(int aRateIndex, int64_t aEnergy_mWh)
{
    using CommodityMetering::Structs::MeteredQuantityStruct::Type;

    const size_t rateCount = mConfig.tariff.rates.size();
    if (aRateIndex >= 0)
    {
        mMeteredEnergy_mWh[static_cast<size_t>(aRateIndex)] += aEnergy_mWh;
    }

    uint32_t componentIds[kMaxRates];
    Type quantities[kMaxRates];
    for (size_t i = 0; i < rateCount; i++)
    {
        componentIds[i]                  = mConfig.tariff.rates[i].componentId;
        quantities[i].tariffComponentIDs = DataModel::List<const uint32_t>(&componentIds[i], 1);
        quantities[i].quantity           = mMeteredEnergy_mWh[i];
    }

    LogErrorOnFailure(mMetering.SetMeteredQuantity(DataModel::MakeNullable(DataModel::List<Type>(quantities, rateCount))));

    uint32_t now_s = 0;
    if (GetMatterEpochNow(now_s))
    {
        LogErrorOnFailure(mMetering.SetMeteredQuantityTimestamp(DataModel::MakeNullable(now_s)));
    }
}
