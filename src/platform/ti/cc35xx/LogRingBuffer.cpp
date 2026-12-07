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

#include <platform/CHIPDeviceConfig.h>
#include <platform/ti/cc35xx/LogRingBuffer.h>

#if CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS

#include <algorithm>
#include <cstring>

#include <FreeRTOS.h>
#include <semphr.h>

namespace {

constexpr size_t kCapacity = CHIP_DEVICE_CONFIG_LOG_RING_BUFFER_SIZE;

// Placed in DRAM_NON_SECURE (see cc35xx_freertos.lds) to keep TCM free
uint8_t __attribute__((section(".bss.diag_log"))) sBuffer[kCapacity];
size_t sHead = 0; // next write position
size_t sSize = 0; // valid bytes

StaticSemaphore_t sLockStorage;
SemaphoreHandle_t sLock = nullptr;

// Lazily created; the first log call happens before the scheduler is running
SemaphoreHandle_t GetLock()
{
    if (sLock == nullptr)
    {
        taskENTER_CRITICAL();
        if (sLock == nullptr)
        {
            sLock = xSemaphoreCreateMutexStatic(&sLockStorage);
        }
        taskEXIT_CRITICAL();
    }
    return sLock;
}

} // namespace

extern "C" void cc35xxLogRingAppend(const char * data, size_t len)
{
    SemaphoreHandle_t lock = GetLock();
    xSemaphoreTake(lock, portMAX_DELAY);

    // Keep only the newest kCapacity bytes of an oversized write
    if (len > kCapacity)
    {
        data += len - kCapacity;
        len = kCapacity;
    }

    size_t first = std::min(len, kCapacity - sHead);
    memcpy(&sBuffer[sHead], data, first);
    memcpy(sBuffer, data + first, len - first);

    sHead = (sHead + len) % kCapacity;
    sSize = std::min(sSize + len, kCapacity);

    xSemaphoreGive(lock);
}

namespace chip {
namespace DeviceLayer {
namespace LogRingBuffer {

size_t Size()
{
    SemaphoreHandle_t lock = GetLock();
    xSemaphoreTake(lock, portMAX_DELAY);
    size_t size = sSize;
    xSemaphoreGive(lock);
    return size;
}

size_t Snapshot(uint8_t * buf, size_t bufSize)
{
    SemaphoreHandle_t lock = GetLock();
    xSemaphoreTake(lock, portMAX_DELAY);

    size_t count = std::min(sSize, bufSize);
    // Oldest byte of the newest `count` bytes
    size_t start = (sHead + kCapacity - count) % kCapacity;
    size_t first = std::min(count, kCapacity - start);
    memcpy(buf, &sBuffer[start], first);
    memcpy(buf + first, sBuffer, count - first);

    xSemaphoreGive(lock);
    return count;
}

} // namespace LogRingBuffer
} // namespace DeviceLayer
} // namespace chip

#endif // CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS
