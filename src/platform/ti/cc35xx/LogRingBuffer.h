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

#ifndef CHIP_DEVICE_CONFIG_LOG_RING_BUFFER_SIZE
#define CHIP_DEVICE_CONFIG_LOG_RING_BUFFER_SIZE 4096
#endif

/**
 * RAM-only ring buffer holding the most recent log output, served through the
 * Diagnostic Logs cluster (EndUserSupport intent). Contents are lost on reboot.
 */
extern "C" void cc35xxLogRingAppend(const char * data, size_t len);

namespace chip {
namespace DeviceLayer {
namespace LogRingBuffer {

/** Number of bytes currently held. */
size_t Size();

/** Copies up to bufSize of the oldest-to-newest held bytes into buf and returns the count. */
size_t Snapshot(uint8_t * buf, size_t bufSize);

} // namespace LogRingBuffer
} // namespace DeviceLayer
} // namespace chip
