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

#include <platform/ti/cc35xx/FwCrashLog.h>

#include <lib/support/CodeUtils.h>
#include <lib/support/logging/CHIPLogging.h>
#include <platform/CHIPDeviceConfig.h>
#include <platform/KeyValueStoreManager.h>
#include <platform/PlatformManager.h>

#include <algorithm>
#include <cstring>

#include <ti/drivers/Power.h>

namespace chip {
namespace DeviceLayer {
namespace FwCrashLog {

namespace {

#if CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS
// Placed in DRAM_NON_SECURE (see cc35xx_freertos.lds) to keep TCM free
uint8_t __attribute__((section(".bss.diag_log"))) sStagingBuffer[kMaxLogSize];
size_t sStagingLen = 0;
#endif // CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS

void PersistAndReset(intptr_t)
{
#if CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS
    if (sStagingLen > 0)
    {
        CHIP_ERROR err = PersistedStorage::KeyValueStoreMgr().Put(kKvsKey, sStagingBuffer, sStagingLen);
        if (err != CHIP_NO_ERROR)
        {
            ChipLogError(DeviceLayer, "Failed to persist FW crash log: %" CHIP_ERROR_FORMAT, err.Format());
        }
    }
#endif // CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS

    ChipLogProgress(DeviceLayer, "Wi-Fi FW crashed, resetting system");
    Power_reset();
}

} // namespace

void OnFwCrash(const uint8_t * logBuffer, size_t logLen)
{
#if CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS
    sStagingLen = (logBuffer != nullptr) ? std::min(logLen, kMaxLogSize) : 0;
    if (sStagingLen > 0)
    {
        memcpy(sStagingBuffer, logBuffer, sStagingLen);
    }
#else
    (void) logBuffer;
    (void) logLen;
#endif // CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS

    if (PlatformMgr().ScheduleWork(PersistAndReset) != CHIP_NO_ERROR)
    {
        PersistAndReset(0);
    }
}

} // namespace FwCrashLog
} // namespace DeviceLayer
} // namespace chip
