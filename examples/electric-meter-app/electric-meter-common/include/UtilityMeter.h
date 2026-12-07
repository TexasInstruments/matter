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

#include "MeterPoint.h"

#include <app/TestEventTriggerDelegate.h>
#include <app/clusters/meter-identification-server/meter-identification-server.h>
#include <system/SystemLayer.h>

/**
 * The electrical utility meter: meter identity on endpoint 1 and the meters
 * on its child endpoints. Runs the update cycle of all meters.
 */
class UtilityMeter : public chip::TestEventTriggerHandler
{
public:
    enum class MeterId : uint8_t
    {
        kGridImport,
        kGridExport,
        kEvCharging,
        kCount
    };

    static UtilityMeter & Instance();

    // Public only so that chip::Platform::New can construct it; use Instance()
    UtilityMeter();

    /** Must be called with the Matter stack lock held, after Server::Init(). */
    CHIP_ERROR Init();

    /** Toggle a meter's simulated load. Must be called with the stack lock held. */
    void Toggle(MeterId aMeter);

    bool AnyRunning() const;

    /** Called on the Matter thread after a button or test event trigger starts or stops a load. */
    using LoadChangedCallback = void (*)(bool aAnyRunning);
    void SetLoadChangedCallback(LoadChangedCallback aCallback) { mLoadChangedCallback = aCallback; }

    // Handles the load on/off and the Commodity Tariff time-shift test event triggers
    CHIP_ERROR HandleEventTrigger(uint64_t eventTrigger) override;

private:
    static void OnUpdateTimer(chip::System::Layer * aLayer, void * aContext);
    void ShiftClock(uint32_t aSeconds);
    void SetLoad(MeterId aMeter, bool aRunning);

    chip::app::Clusters::MeterIdentification::Instance mMeterIdentification;
    MeterPoint mMeters[static_cast<size_t>(MeterId::kCount)];
    LoadChangedCallback mLoadChangedCallback = nullptr;
};
