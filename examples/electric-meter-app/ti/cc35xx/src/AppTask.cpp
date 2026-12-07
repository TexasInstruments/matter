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

#include "AppTask.h"
#include "AppConfig.h"
#include "AppEvent.h"
#include "UtilityMeter.h"

#include <examples/platform/ti/cc35xx/DiagnosticLogsProviderDelegateImpl.h>

#include "FreeRTOS.h"

#include <credentials/DeviceAttestationCredsProvider.h>
#include <credentials/examples/DeviceAttestationCredsExample.h>
#include <examples/platform/ti/TIDeviceAttestationCreds.h>

#include <DeviceInfoProviderImpl.h>
#include <platform/CHIPDeviceLayer.h>

#if CHIP_DEVICE_CONFIG_ENABLE_OTA_REQUESTOR
#include <app/clusters/ota-requestor/BDXDownloader.h>
#include <app/clusters/ota-requestor/CodegenIntegration.h>
#include <app/clusters/ota-requestor/DefaultOTARequestor.h>
#include <app/clusters/ota-requestor/DefaultOTARequestorDriver.h>
#include <app/clusters/ota-requestor/DefaultOTARequestorStorage.h>
#include <platform/ti/cc35xx/OTAImageProcessorImpl.h>
#endif

#include <CHIPDeviceManager.h>
#include <DeviceCallbacks.h>
#include <crypto/PSAOperationalKeystore.h>
#include <lib/support/CHIPMem.h>
#include <lib/support/CHIPPlatformMemory.h>

#include <app/clusters/identify-server/identify-server.h>
#include <app/server/Server.h>
#include <setup_payload/OnboardingCodesUtil.h>

#include <app/TestEventTriggerDelegate.h>
#include <app/clusters/diagnostic-logs-server/diagnostic-logs-server.h>
#include <src/platform/ti/cc35xx/DefaultTestEventTriggerDelegate.h>

#include <platform/ti/cc35xx/ConnectivityManagerImpl.h>

#include <app/clusters/network-commissioning/CodegenInstance.h>
#include <data-model-providers/codegen/Instance.h>
#include <platform/ti/cc35xx/NetworkCommissioningWiFiDriver.h>

#include <ti/drivers/apps/Button.h>
#include <ti/drivers/apps/LED.h>

/* syscfg */
#include <ti_drivers_config.h>

#define APP_TASK_STACK_SIZE (9 * 1024)
#define APP_TASK_PRIORITY 4
#define APP_EVENT_QUEUE_SIZE 10

#define OPEN_COMMISSIONING_WINDOW_DURATION 300

#define UTILITY_METER_IDENTIFY_ENDPOINT 1

using namespace ::chip;
using namespace ::chip::app;
using namespace ::chip::Credentials;
using namespace ::chip::DeviceLayer;
using namespace ::chip::DeviceManager;

static TaskHandle_t sAppTaskHandle;
static QueueHandle_t sAppEventQueue;
static LED_Handle sAppRedHandle;
static LED_Handle sAppGreenHandle;
static LED_Handle sAppBlueHandle;
static Button_Handle sAppLeftHandle;
static Button_Handle sAppRightHandle;
static DeviceInfoProviderImpl sExampleDeviceInfoProvider;

AppTask AppTask::sAppTask;

static DeviceCallbacks EchoCallbacks;

extern "C" void CC35XXWifiInit(void);

uint8_t sTestEventTriggerEnableKey[TestEventTriggerDelegate::kEnableKeyLength] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                                                                   0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff };

#if CHIP_DEVICE_CONFIG_ENABLE_OTA_REQUESTOR
static DefaultOTARequestor sRequestorCore;
static DefaultOTARequestorStorage sRequestorStorage;
static DefaultOTARequestorDriver sRequestorUser;
static BDXDownloader sDownloader;
static OTAImageProcessorImpl sImageProcessor;

void InitializeOTARequestor(void)
{
    // Initialize and interconnect the Requestor and Image Processor objects
    SetRequestorInstance(&sRequestorCore);

    sRequestorStorage.Init(Server::GetInstance().GetPersistentStorage());
    LogErrorOnFailure(sRequestorCore.Init(Server::GetInstance(), sRequestorStorage, sRequestorUser, sDownloader,
                                          GetOTARequestorAttributes(), GetDefaultOTARequestorEventGenerator()));
    sImageProcessor.SetOTADownloader(&sDownloader);
    sDownloader.SetImageProcessorDelegate(&sImageProcessor);
    sRequestorUser.Init(&sRequestorCore, &sImageProcessor);
}
#endif // CHIP_DEVICE_CONFIG_ENABLE_OTA_REQUESTOR

::Identify stIdentify = { UTILITY_METER_IDENTIFY_ENDPOINT, AppTask::IdentifyStartHandler, AppTask::IdentifyStopHandler,
                          Clusters::Identify::IdentifyTypeEnum::kVisibleIndicator, AppTask::TriggerIdentifyEffectHandler };

int AppTask::StartAppTask()
{
    sAppEventQueue = xQueueCreate(APP_EVENT_QUEUE_SIZE, sizeof(AppEvent));
    if (sAppEventQueue == NULL)
    {
        PLAT_LOG("Failed to allocate app event queue");
        while (1)
            ;
    }

    // Start App task.
    if (xTaskCreate(AppTaskMain, "APP", APP_TASK_STACK_SIZE / sizeof(StackType_t), NULL, APP_TASK_PRIORITY, &sAppTaskHandle) !=
        pdPASS)
    {
        PLAT_LOG("Failed to create app task");
        while (1)
            ;
    }
    return 0;
}

void DeviceEventCallback(const ChipDeviceEvent * event, intptr_t arg)
{
    switch (event->Type)
    {
    case DeviceEventType::kCHIPoBLEConnectionEstablished:
        PLAT_LOG("CHIPoBLE connection established");
        break;

    case DeviceEventType::kCHIPoBLEConnectionClosed:
        PLAT_LOG("CHIPoBLE disconnected");
        break;

    case DeviceEventType::kCommissioningComplete: {
        PLAT_LOG("Commissioning complete");
        AppEvent appEvent;
        appEvent.Type = AppEvent::kEventType_Commissioned;
        GetAppTask().PostEvent(&appEvent);
        break;
    }

    case DeviceEventType::kDnssdInitialized:
#if CHIP_DEVICE_CONFIG_ENABLE_OTA_REQUESTOR
        InitializeOTARequestor();
#endif
        break;
    }
}

int AppTask::Init()
{
    cc35xxLogInit();

    // Init Chip memory management before the stack
    if (Platform::MemoryInit() != CHIP_NO_ERROR)
    {
        PLAT_LOG("Platform::MemoryInit() failed");
        while (1)
            ;
    }

    PLAT_LOG("Software Version: %d", CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION);
    PLAT_LOG("Software Version String: %s", CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION_STRING);

    psa_crypto_init();

    // Initialize Platform Manager and Wi-Fi stack via Connectivity Manager
    CHIP_ERROR ret = PlatformMgr().InitChipStack();
    if (ret != CHIP_NO_ERROR)
    {
        PLAT_LOG("PlatformMgr().InitChipStack() failed");
        while (1)
            ;
    }

    PLAT_LOG("Start CHIPDeviceManager and Start Event Loop Task");
    CHIPDeviceManager & deviceMgr = CHIPDeviceManager::GetInstance();
    ret                           = deviceMgr.Init(&EchoCallbacks);
    if (ret != CHIP_NO_ERROR)
    {
        PLAT_LOG("CHIPDeviceManager::Init() failed: %s", ErrorStr(ret));
        while (1)
            ;
    }

    // Initialize device attestation config
#ifdef TI_ATTESTATION_CREDENTIALS
    SetDeviceAttestationCredentialsProvider(TI::GetTIDacProvider());
#else
    SetDeviceAttestationCredentialsProvider(Examples::GetExampleDACProvider());
#endif

    // Init ZCL Data Model and start server
    PLAT_LOG("Initialize Server");
    static CommonCaseDeviceServerInitParams initParams;
    static DefaultTestEventTriggerDelegate sTestEventTriggerDelegate{ ByteSpan(sTestEventTriggerEnableKey) };
    static DefaultTestEventTriggerHandler sTestEventTriggerHandler;
    VerifyOrDie(sTestEventTriggerDelegate.AddHandler(&sTestEventTriggerHandler) == CHIP_NO_ERROR);
    VerifyOrDie(sTestEventTriggerDelegate.AddHandler(&UtilityMeter::Instance()) == CHIP_NO_ERROR);
    UtilityMeter::Instance().SetLoadChangedCallback(PostLoadChanged);
    initParams.testEventTriggerDelegate = &sTestEventTriggerDelegate;

    // Use PSAOperationalKeystore since PSA crypto implementation (chip_crypto = PSA) is used for CC35xx
    static chip::Crypto::PSAOperationalKeystore sPsaOperationalKeystore;
    initParams.operationalKeystore = &sPsaOperationalKeystore;

    (void) initParams.InitializeStaticResourcesBeforeServerInit();
    initParams.dataModelProvider = CodegenDataModelProviderInstance(initParams.persistentStorageDelegate);

    // Initialize info provider
    sExampleDeviceInfoProvider.SetStorageDelegate(initParams.persistentStorageDelegate);
    SetDeviceInfoProvider(&sExampleDeviceInfoProvider);

    // Register the NetworkCommissioning cluster so its FeatureMap and other
    // EXTERNAL_STORAGE attributes are served by the cluster implementation
    // rather than falling through to ember (which returns kFailure for them).
    static chip::app::Clusters::NetworkCommissioning::Instance sNetCommInstance(
        0, &chip::DeviceLayer::NetworkCommissioning::CC35XXWiFiDriver::GetInstance());
    LogErrorOnFailure(sNetCommInstance.Init());

    ret = Server::GetInstance().Init(initParams);
    if (ret != CHIP_NO_ERROR)
    {
        PLAT_LOG("Server::Init() failed: %s", ErrorStr(ret));
        while (1)
            ;
    }

    app::Clusters::DiagnosticLogs::DiagnosticLogsServer::Instance().SetDiagnosticLogsProviderDelegate(
        kRootEndpointId, &app::Clusters::DiagnosticLogs::LogProvider::GetInstance());

    LogErrorOnFailure(PlatformMgr().AddEventHandler(DeviceEventCallback, reinterpret_cast<intptr_t>(nullptr)));

    uiInit();

    PlatformMgr().LockChipStack();
    ret = UtilityMeter::Instance().Init();
    PlatformMgr().UnlockChipStack();
    if (ret != CHIP_NO_ERROR)
    {
        PLAT_LOG("UtilityMeter::Init() failed: %s", ErrorStr(ret));
        while (1)
            ;
    }

    ConfigurationMgr().LogDeviceConfig();

    // Advertise both BLE (for first-time commissioning) and on-network (for re-commissioning)
    PrintOnboardingCodes(RendezvousInformationFlags(RendezvousInformationFlag::kBLE, RendezvousInformationFlag::kOnNetwork));

    // ConnectivityManager::_Init() returns without waiting for IP if no saved credentials.
    // Notify only when we actually have an IP (no-op on first boot before commissioning).
    if (ConnectivityMgrImpl()._HaveIPv4InternetConnectivity() || ConnectivityMgrImpl()._HaveIPv6InternetConnectivity())
    {
        ConnectivityManagerImpl::_OnIpAcquired();
    }

    // We only open a commissioning window during device init if we are not commissioned onto a fabric already
    if (Server::GetInstance().GetFabricTable().FabricCount() == 0)
    {
        // Red LED blinks until the device is commissioned
        LED_setOn(sAppRedHandle, LED_BRIGHTNESS_MAX);
        LED_startBlinking(sAppRedHandle, 500 /* ms */, LED_BLINK_FOREVER);

        if (Server::GetInstance().GetCommissioningWindowManager().OpenBasicCommissioningWindow(
                System::Clock::Seconds32(OPEN_COMMISSIONING_WINDOW_DURATION)) == CHIP_NO_ERROR)
        {
            PLAT_LOG("Opened Matter Commissioning Window");
        }
        else
        {
            PLAT_LOG("OpenBasicCommissioningWindow() failed");
        }
    }
    return 0;
}

void AppTask::AppTaskMain(void * pvParameter)
{
    AppEvent event;

    sAppTask.Init();

    while (1)
    {
        /* Task pend until we have stuff to do */
        if (xQueueReceive(sAppEventQueue, &event, portMAX_DELAY) == pdTRUE)
        {
            sAppTask.DispatchEvent(&event);
        }
    }
}

void AppTask::PostEvent(const AppEvent * aEvent)
{
    if (sAppEventQueue == NULL)
    {
        PLAT_LOG("Event Queue is NULL should never happen");
        return;
    }

    if (xQueueSend(sAppEventQueue, aEvent, 1) != pdTRUE)
    {
        PLAT_LOG("Failed to post event to app task event queue");
    }
}

// Runs on the Matter thread
void AppTask::ToggleMeter(intptr_t aMeterId)
{
    UtilityMeter::Instance().Toggle(static_cast<UtilityMeter::MeterId>(aMeterId));
}

void AppTask::PostLoadChanged(bool aAnyRunning)
{
    AppEvent event;
    event.Type                 = AppEvent::kEventType_LoadChanged;
    event.LoadEvent.AnyRunning = aAnyRunning;
    sAppTask.PostEvent(&event);
}

void AppTask::DispatchEvent(AppEvent * aEvent)
{
    switch (aEvent->Type)
    {
    case AppEvent::kEventType_ButtonLeft:
        if (AppEvent::kAppEventButtonType_Clicked == aEvent->ButtonEvent.Type)
        {
            PLAT_LOG("Left button clicked: toggle grid import");
            LogErrorOnFailure(PlatformMgr().ScheduleWork(ToggleMeter, static_cast<intptr_t>(UtilityMeter::MeterId::kGridImport)));
        }
        else if (AppEvent::kAppEventButtonType_LongClicked == aEvent->ButtonEvent.Type)
        {
            PLAT_LOG("Left button long clicked, scheduling factory reset");
            chip::Server::GetInstance().ScheduleFactoryReset();
        }
        break;

    case AppEvent::kEventType_ButtonRight:
        if (AppEvent::kAppEventButtonType_Clicked == aEvent->ButtonEvent.Type)
        {
            PLAT_LOG("Right button clicked: toggle EV charging");
            LogErrorOnFailure(PlatformMgr().ScheduleWork(ToggleMeter, static_cast<intptr_t>(UtilityMeter::MeterId::kEvCharging)));
        }
        else if (AppEvent::kAppEventButtonType_LongClicked == aEvent->ButtonEvent.Type)
        {
            PLAT_LOG("Right button long clicked: toggle grid export");
            LogErrorOnFailure(PlatformMgr().ScheduleWork(ToggleMeter, static_cast<intptr_t>(UtilityMeter::MeterId::kGridExport)));
        }
        break;

    case AppEvent::kEventType_LoadChanged:
        if (aEvent->LoadEvent.AnyRunning)
        {
            LED_setOn(sAppBlueHandle, LED_BRIGHTNESS_MAX);
        }
        else
        {
            LED_setOff(sAppBlueHandle);
        }
        break;

    case AppEvent::kEventType_Commissioned:
        LED_stopBlinking(sAppRedHandle);
        LED_setOff(sAppRedHandle);
        break;

    case AppEvent::kEventType_IdentifyStart:
        LED_setOn(sAppGreenHandle, LED_BRIGHTNESS_MAX);
        LED_startBlinking(sAppGreenHandle, 1000, LED_BLINK_FOREVER);
        PLAT_LOG("Identify started");
        break;

    case AppEvent::kEventType_IdentifyStop:
        LED_stopBlinking(sAppGreenHandle);
        LED_setOff(sAppGreenHandle);
        PLAT_LOG("Identify stopped");
        break;

    case AppEvent::kEventType_None:
    default:
        break;
    }
}

void AppTask::IdentifyStartHandler(::Identify *)
{
    AppEvent event;
    event.Type = AppEvent::kEventType_IdentifyStart;
    sAppTask.PostEvent(&event);
}

void AppTask::IdentifyStopHandler(::Identify *)
{
    AppEvent event;
    event.Type = AppEvent::kEventType_IdentifyStop;
    sAppTask.PostEvent(&event);
}

void AppTask::TriggerIdentifyEffectHandler(::Identify * identify)
{
    switch (identify->mCurrentEffectIdentifier)
    {
    case Clusters::Identify::EffectIdentifierEnum::kBlink:
    case Clusters::Identify::EffectIdentifierEnum::kBreathe:
    case Clusters::Identify::EffectIdentifierEnum::kOkay:
        IdentifyStartHandler(identify);
        break;
    case Clusters::Identify::EffectIdentifierEnum::kFinishEffect:
    case Clusters::Identify::EffectIdentifierEnum::kStopEffect:
        IdentifyStopHandler(identify);
        break;
    default:
        PLAT_LOG("Identify effect not supported");
        break;
    }
}

void AppTask::ButtonLeftEventHandler(Button_Handle handle, Button_EventMask events)
{
    AppEvent event;
    event.Type             = AppEvent::kEventType_ButtonLeft;
    event.ButtonEvent.Type = AppEvent::kAppEventButtonType_None;

    if (events & Button_EV_CLICKED)
    {
        event.ButtonEvent.Type = AppEvent::kAppEventButtonType_Clicked;
    }
    else if (events & Button_EV_LONGCLICKED)
    {
        event.ButtonEvent.Type = AppEvent::kAppEventButtonType_LongClicked;
    }
    // button callbacks are in ISR context
    if (xQueueSendFromISR(sAppEventQueue, &event, NULL) != pdPASS)
    {
        /* Failed to post the message */
    }
}

void AppTask::ButtonRightEventHandler(Button_Handle handle, Button_EventMask events)
{
    AppEvent event;
    event.Type             = AppEvent::kEventType_ButtonRight;
    event.ButtonEvent.Type = AppEvent::kAppEventButtonType_None;

    if (events & Button_EV_CLICKED)
    {
        event.ButtonEvent.Type = AppEvent::kAppEventButtonType_Clicked;
    }
    else if (events & Button_EV_LONGCLICKED)
    {
        event.ButtonEvent.Type = AppEvent::kAppEventButtonType_LongClicked;
    }
    // button callbacks are in ISR context
    if (xQueueSendFromISR(sAppEventQueue, &event, NULL) != pdPASS)
    {
        /* Failed to post the message */
    }
}

void AppTask::uiInit(void)
{
    LED_Params ledParams;

    // Initialize LEDs
    PLAT_LOG("Initialize LEDs");
    LED_init();

    LED_Params_init(&ledParams); // default PWM LED
    sAppRedHandle = LED_open(CONFIG_LED_0, &ledParams);
    LED_setOff(sAppRedHandle);

    LED_Params_init(&ledParams); // default PWM LED
    sAppGreenHandle = LED_open(CONFIG_LED_1, &ledParams);
    LED_setOff(sAppGreenHandle);

    LED_Params_init(&ledParams); // default PWM LED
    sAppBlueHandle = LED_open(CONFIG_LED_2, &ledParams);
    LED_setOff(sAppBlueHandle);

    Button_Params buttonParams;

    // Initialize buttons
    PLAT_LOG("Initialize buttons");
    Button_init();

    Button_Params_init(&buttonParams);
    buttonParams.buttonEventMask   = Button_EV_CLICKED | Button_EV_LONGCLICKED;
    buttonParams.longPressDuration = 1000U; // ms
    sAppLeftHandle                 = Button_open(CONFIG_BUTTON_0, &buttonParams);
    Button_setCallback(sAppLeftHandle, ButtonLeftEventHandler);

    Button_Params_init(&buttonParams);
    buttonParams.buttonEventMask   = Button_EV_CLICKED | Button_EV_LONGCLICKED;
    buttonParams.longPressDuration = 1000U; // ms
    sAppRightHandle                = Button_open(CONFIG_BUTTON_1, &buttonParams);
    Button_setCallback(sAppRightHandle, ButtonRightEventHandler);
}
