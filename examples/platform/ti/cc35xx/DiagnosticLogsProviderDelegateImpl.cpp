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

#include "DiagnosticLogsProviderDelegateImpl.h"

#include <lib/support/CHIPMem.h>
#include <platform/CHIPDeviceConfig.h>
#include <platform/KeyValueStoreManager.h>
#include <platform/ti/cc35xx/FwCrashLog.h>
#include <platform/ti/cc35xx/LogRingBuffer.h>

#include <algorithm>
#include <cstring>

#if !CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS
#error "The CC35XX diagnostic logs provider requires CHIP_DEVICE_CONFIG_CC35XX_DIAG_LOGS 1 in CHIPProjectConfig.h"
#endif

using namespace chip;
using namespace chip::DeviceLayer;
using namespace chip::app::Clusters::DiagnosticLogs;

LogProvider LogProvider::sInstance;

namespace {

// Reads up to bufSize bytes of the persisted crash log into buf. Returns the count, or 0 if there is none.
size_t ReadCrashLog(uint8_t * buf, size_t bufSize)
{
    size_t len     = 0;
    CHIP_ERROR err = PersistedStorage::KeyValueStoreMgr().Get(FwCrashLog::kKvsKey, buf, bufSize, &len);
    // A log larger than buf is truncated, not an error
    VerifyOrReturnValue(err == CHIP_NO_ERROR || err == CHIP_ERROR_BUFFER_TOO_SMALL, 0);
    return len;
}

} // namespace

size_t LogProvider::GetSizeForIntent(IntentEnum intent)
{
    switch (intent)
    {
    case IntentEnum::kEndUserSupport:
        return LogRingBuffer::Size();
    case IntentEnum::kCrashLogs: {
        // The stored log only changes across a reset (written just before Power_reset(), wiped by
        // factory reset), so its size is read once per boot. The KVS cannot report the size of an
        // item without reading it.
        if (!mCrashLogSize.has_value())
        {
            auto * buf = static_cast<uint8_t *>(Platform::MemoryAlloc(FwCrashLog::kMaxLogSize));
            VerifyOrReturnValue(buf != nullptr, 0);
            mCrashLogSize = ReadCrashLog(buf, FwCrashLog::kMaxLogSize);
            Platform::MemoryFree(buf);
        }
        return *mCrashLogSize;
    }
    default:
        return 0;
    }
}

CHIP_ERROR LogProvider::StartLogCollection(IntentEnum intent, LogSessionHandle & outHandle, Optional<uint64_t> & outTimeStamp,
                                           Optional<uint64_t> & outTimeSinceBoot)
{
    // The cluster allows a single BDX transfer, so an open session here was never ended (e.g. the
    // transfer failed to start after StartLogCollection succeeded) and is reclaimed
    ReleaseSession();

    size_t capacity = 0;
    switch (intent)
    {
    case IntentEnum::kEndUserSupport:
        capacity = LogRingBuffer::Size();
        break;
    case IntentEnum::kCrashLogs:
        capacity = FwCrashLog::kMaxLogSize;
        break;
    default:
        return CHIP_ERROR_NOT_FOUND;
    }
    VerifyOrReturnError(capacity > 0, CHIP_ERROR_NOT_FOUND);

    mData = static_cast<uint8_t *>(Platform::MemoryAlloc(capacity));
    VerifyOrReturnError(mData != nullptr, CHIP_ERROR_NO_MEMORY);

    mLength = (intent == IntentEnum::kCrashLogs) ? ReadCrashLog(mData, capacity) : LogRingBuffer::Snapshot(mData, capacity);
    if (mLength == 0)
    {
        ReleaseSession();
        return CHIP_ERROR_NOT_FOUND;
    }

    mOffset        = 0;
    mSessionHandle = 0;
    outHandle      = mSessionHandle;
    return CHIP_NO_ERROR;
}

CHIP_ERROR LogProvider::CollectLog(LogSessionHandle sessionHandle, MutableByteSpan & outBuffer, bool & outIsEndOfLog)
{
    VerifyOrReturnError(sessionHandle != kInvalidLogSessionHandle && sessionHandle == mSessionHandle, CHIP_ERROR_INVALID_ARGUMENT);

    size_t count = std::min(mLength - mOffset, outBuffer.size());
    memcpy(outBuffer.data(), mData + mOffset, count);
    outBuffer.reduce_size(count);

    mOffset += count;
    outIsEndOfLog = (mOffset == mLength);
    return CHIP_NO_ERROR;
}

CHIP_ERROR LogProvider::EndLogCollection(LogSessionHandle sessionHandle, CHIP_ERROR)
{
    VerifyOrReturnError(sessionHandle != kInvalidLogSessionHandle && sessionHandle == mSessionHandle, CHIP_ERROR_INVALID_ARGUMENT);

    ReleaseSession();
    return CHIP_NO_ERROR;
}

CHIP_ERROR LogProvider::GetLogForIntent(IntentEnum intent, MutableByteSpan & outBuffer, Optional<uint64_t> & outTimeStamp,
                                        Optional<uint64_t> & outTimeSinceBoot)
{
    // Read directly into outBuffer so a response-payload request neither allocates nor disturbs an
    // in-progress BDX session
    size_t len = 0;
    switch (intent)
    {
    case IntentEnum::kEndUserSupport:
        len = LogRingBuffer::Snapshot(outBuffer.data(), outBuffer.size());
        break;
    case IntentEnum::kCrashLogs:
        len = ReadCrashLog(outBuffer.data(), outBuffer.size());
        break;
    default:
        break;
    }
    VerifyOrReturnError(len > 0, CHIP_ERROR_NOT_FOUND);

    outBuffer.reduce_size(len);
    return CHIP_NO_ERROR;
}

void LogProvider::ReleaseSession()
{
    Platform::MemoryFree(mData);
    mData          = nullptr;
    mLength        = 0;
    mOffset        = 0;
    mSessionHandle = kInvalidLogSessionHandle;
}
