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

#include <cstdint>

/**
 * Produces the readings of one meter. A running load draws a constant power at
 * the nominal mains voltage; a stopped load reads 0 W.
 *
 * This is the file a product replaces with a driver for the metering chip.
 */
class SimulatedLoad
{
public:
    struct Reading
    {
        int64_t activePower_mW;
        int64_t voltage_mV;
        int64_t activeCurrent_mA;
    };

    explicit SimulatedLoad(int64_t ratedPower_mW) : mRatedPower_mW(ratedPower_mW) {}

    void SetRunning(bool running) { mRunning = running; }
    bool IsRunning() const { return mRunning; }

    /**
     * Advance the simulation by aElapsed_ms and return the new reading.
     * Energy accumulates only while the load is running.
     */
    Reading Sample(uint32_t aElapsed_ms);

    /** Energy since boot in mWh. */
    int64_t CumulativeEnergy_mWh() const { return mCumulative_mWh; }
    /** Energy of the last sample period in mWh. */
    int64_t PeriodicEnergy_mWh() const { return mPeriodic_mWh; }

private:
    const int64_t mRatedPower_mW;
    bool mRunning           = false;
    int64_t mCumulative_mWh = 0;
    int64_t mPeriodic_mWh   = 0;
    // Sub-mWh remainder carried between samples, in mW*ms
    int64_t mRemainder_mWms = 0;
};
