/*
 *
 *    Copyright (c) 2026 Project CHIP Authors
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

#include <cstddef>
#include <cstdint>

#ifndef CHIP_DEVICE_CONFIG_MAX_DIAG_LOG_SIZE
#define CHIP_DEVICE_CONFIG_MAX_DIAG_LOG_SIZE 2048
#endif

namespace chip {
namespace DeviceLayer {
namespace FwCrashLog {

// KVS key holding the most recent Wi-Fi firmware crash log. Written at crash time and
// served through the Diagnostic Logs cluster (CrashLogs intent) after the reboot.
inline constexpr char kKvsKey[]     = "ti/diag/crash";
inline constexpr size_t kMaxLogSize = CHIP_DEVICE_CONFIG_MAX_DIAG_LOG_SIZE;

/**
 * Called from the WLAN_EVENT_FW_CRASH handler. Schedules a system reset, since the Wi-Fi
 * stack cannot recover from a firmware crash.
 *
 * With CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS, it first copies (and truncates to kMaxLogSize)
 * the driver-owned buffer, which is only valid for the duration of the event callback, and
 * persists it to KVS before the reset. A null or empty buffer still results in a reset.
 */
void OnFwCrash(const uint8_t * logBuffer, size_t logLen);

} // namespace FwCrashLog
} // namespace DeviceLayer
} // namespace chip
