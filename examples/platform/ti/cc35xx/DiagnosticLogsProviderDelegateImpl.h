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

#include <app/clusters/diagnostic-logs-server/DiagnosticLogsProviderDelegate.h>
#include <lib/support/Span.h>

#include <optional>

namespace chip {
namespace app {
namespace Clusters {
namespace DiagnosticLogs {

/**
 * Serves the Diagnostic Logs cluster on CC35XX:
 *  - EndUserSupport: RAM ring buffer of recent log output (lost on reboot)
 *  - CrashLogs: Wi-Fi firmware crash log persisted in KVS at crash time and kept until the next crash overwrites it
 *  - NetworkDiag: not supported
 *
 * Only one log session is supported at a time, matching the single BDX transfer the cluster allows.
 */
class LogProvider : public DiagnosticLogsProviderDelegate
{
public:
    static LogProvider & GetInstance() { return sInstance; }

    CHIP_ERROR StartLogCollection(IntentEnum intent, LogSessionHandle & outHandle, Optional<uint64_t> & outTimeStamp,
                                  Optional<uint64_t> & outTimeSinceBoot) override;
    CHIP_ERROR EndLogCollection(LogSessionHandle sessionHandle, CHIP_ERROR error) override;
    CHIP_ERROR CollectLog(LogSessionHandle sessionHandle, MutableByteSpan & outBuffer, bool & outIsEndOfLog) override;
    size_t GetSizeForIntent(IntentEnum intent) override;
    CHIP_ERROR GetLogForIntent(IntentEnum intent, MutableByteSpan & outBuffer, Optional<uint64_t> & outTimeStamp,
                               Optional<uint64_t> & outTimeSinceBoot) override;

private:
    LogProvider() = default;

    void ReleaseSession();

    static LogProvider sInstance;

    LogSessionHandle mSessionHandle = kInvalidLogSessionHandle;
    uint8_t * mData                 = nullptr;
    size_t mLength                  = 0;
    size_t mOffset                  = 0;
    std::optional<size_t> mCrashLogSize;
};

} // namespace DiagnosticLogs
} // namespace Clusters
} // namespace app
} // namespace chip
