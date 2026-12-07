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

/**
 * Demo tariff tables, one per meter. All tariffs belong to one demo contract
 * (same provider and currency) and use the Pricing feature only.
 *
 * Times are UTC minutes since midnight. Each tariff applies the same slots on
 * every day of the week. Slots must cover the whole day without overlap.
 */

#pragma once

#include <lib/support/Span.h>

#include <cstdint>

namespace DemoTariffs {

inline constexpr char kProviderName[] = "Demo Utility";

// ISO 4217 USD; with 5 decimal points one price unit is 1/1000 of a cent
inline constexpr uint16_t kCurrencyCode  = 840;
inline constexpr uint8_t kDecimalPoints  = 5;

struct Rate
{
    uint32_t componentId;
    const char * label;
    int64_t pricePerKWh;
};

struct Slot
{
    uint32_t dayEntryId;
    uint16_t startTime; // minutes since midnight
    uint16_t duration;  // minutes
    uint32_t componentId;
};

struct Tariff
{
    const char * label;
    chip::Span<const Rate> rates;
    chip::Span<const Slot> slots;
};

// Grid import: peak 16:00-20:00, off-peak otherwise
inline constexpr Rate kImportRates[] = {
    { 1, "Off-peak", 15'000 },
    { 2, "Peak", 35'000 },
};
inline constexpr Slot kImportSlots[] = {
    { 10, 0, 960, 1 },
    { 11, 960, 240, 2 },
    { 12, 1200, 240, 1 },
};

// Grid export: one flat feed-in rate
inline constexpr Rate kExportRates[] = {
    { 1, "Feed-in", 8'000 },
};
inline constexpr Slot kExportSlots[] = {
    { 10, 0, 1440, 1 },
};

// EV charging: off-peak 23:00-07:00 (crosses midnight), peak otherwise
inline constexpr Rate kEvRates[] = {
    { 1, "EV off-peak", 9'000 },
    { 2, "EV peak", 30'000 },
};
inline constexpr Slot kEvSlots[] = {
    { 10, 0, 420, 1 },
    { 11, 420, 960, 2 },
    { 12, 1380, 60, 1 },
};

inline constexpr Tariff kImport = { "Grid import", chip::Span<const Rate>(kImportRates), chip::Span<const Slot>(kImportSlots) };
inline constexpr Tariff kExport = { "Grid export", chip::Span<const Rate>(kExportRates), chip::Span<const Slot>(kExportSlots) };
inline constexpr Tariff kEv     = { "EV charging", chip::Span<const Rate>(kEvRates), chip::Span<const Slot>(kEvSlots) };

} // namespace DemoTariffs
