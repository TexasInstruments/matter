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

#include "SimulatedLoad.h"

namespace {

// 230 V / 50 Hz mains
constexpr int64_t kNominalVoltage_mV = 230'000;
constexpr int64_t kMsPerHour         = 3'600'000;

} // namespace

SimulatedLoad::Reading SimulatedLoad::Sample(uint32_t aElapsed_ms)
{
    const int64_t power_mW = mRunning ? mRatedPower_mW : 0;

    // mW * ms / (ms per hour) = mWh
    const int64_t energy_mWms = power_mW * aElapsed_ms + mRemainder_mWms;
    mPeriodic_mWh             = energy_mWms / kMsPerHour;
    mRemainder_mWms           = energy_mWms % kMsPerHour;
    mCumulative_mWh += mPeriodic_mWh;

    return { .activePower_mW   = power_mW,
             .voltage_mV       = kNominalVoltage_mV,
             .activeCurrent_mA = power_mW * 1000 / kNominalVoltage_mV };
}
