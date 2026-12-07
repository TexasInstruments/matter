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

#pragma once

#include "DemoTariffs.h"
#include "SimulatedLoad.h"

#include <CommodityPriceDelegate.h>
#include <CommodityTariffInstance.h>
#include <ElectricalSensorManager.h>
#include <app-common/zap-generated/cluster-objects.h>
#include <app/clusters/commodity-metering-server/commodity-metering-server.h>

#include <array>

/**
 * Everything for one meter endpoint: power and energy measurement, power
 * topology, tariff, price and metered energy per tariff component.
 */
class MeterPoint
{
public:
    enum class Flow : uint8_t
    {
        kImport,
        kExport,
    };

    struct Config
    {
        chip::EndpointId endpointId;
        const char * name;
        Flow flow;
        uint8_t powerSourceTag;
        int64_t ratedPower_mW;
        const DemoTariffs::Tariff & tariff;
    };

    explicit MeterPoint(const Config & config);

    MeterPoint(const MeterPoint &)             = delete;
    MeterPoint & operator=(const MeterPoint &) = delete;

    CHIP_ERROR Init();

    /** Run one update cycle: sample the load and update all clusters. */
    void Update(uint32_t aElapsed_ms);

    /** Re-evaluate the current tariff slot after a clock change. */
    void SyncTariffTime();

    void SetRunning(bool running) { mLoad.SetRunning(running); }
    bool IsRunning() const { return mLoad.IsRunning(); }
    const char * Name() const { return mConfig.name; }

private:
    static constexpr size_t kMaxRates = 4;
    static constexpr size_t kMaxSlots = 8;
    static constexpr size_t kTagCount = 5;

    CHIP_ERROR InitSensor();
    CHIP_ERROR LoadTariff();
    CHIP_ERROR InitPriceAndMetering();
    void SetTagList();

    /** Index into the tariff rates of the rate that applies now, or -1 if the time is not known. */
    int ActiveRateIndex() const;
    void UpdatePrice(int aRateIndex);
    void UpdateMetering(int aRateIndex, int64_t aEnergy_mWh);

    const Config & mConfig;
    SimulatedLoad mLoad;

    chip::app::Clusters::ElectricalSensorManager mSensor;

    chip::app::Clusters::CommodityTariff::CommodityTariffDelegate mTariffDelegate;
    chip::app::Clusters::CommodityTariff::CommodityTariffInstance mTariff;

    chip::app::Clusters::CommodityPrice::CommodityPriceDelegate mPriceDelegate;
    chip::app::Clusters::CommodityPrice::CommodityPriceInstance mPrice;

    chip::app::Clusters::CommodityMetering::Instance mMetering;

    // Energy billed per tariff rate, same order as the tariff rates
    std::array<int64_t, kMaxRates> mMeteredEnergy_mWh{};
    int mPricedRateIndex = -1;
    // False until the first energy report, so an idle meter still publishes its initial values
    bool mReportedOnce = false;

    std::array<chip::app::Clusters::Descriptor::Structs::SemanticTagStruct::Type, kTagCount> mTags;
};
