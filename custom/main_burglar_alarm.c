/**
 * @file main_burglar_alarm.c
 * @brief Main task implementation for burglar alarm application.
 *
 * This file contains the main message loop that handles RIL events,
 * SMS reception, UART commands, and system initialization.
 *
 * @author Naderi
 * @date Sep 23, 2025
 */


#define  __Burglar_Alarm__
#ifdef __Burglar_Alarm__

// RIL and system headers
#include "ril.h"
#include "ril_sms.h"
#include "ril_telephony.h"
#include "ril_system.h"

// Quectel OpenCPU standard libraries
#include "ql_stdlib.h"
#include "ql_error.h"
#include "ql_trace.h"
#include "ql_uart.h"
#include "ql_system.h"
#include "ql_memory.h"
#include "ql_timer.h"
#include "ql_gprs.h"
#include "ql_fs.h"

// Custom configuration
#include "custom_feature_def.h"
#include "fota_main.h"
#include "device_load_config.h"
#include "main_burglar_alarm.h"
#include "sayeh_uart.h"
#include "sayeh_sms.h"
#include "sayeh_ufs.h"
//#include "sayeh_fota.h"
//#include "device_load_config.h"
#include "sayeh_text_parser.h"

#if (defined(__OCPU_RIL_SUPPORT__) && defined(__OCPU_RIL_SMS_SUPPORT__))

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/

#define TASK_ID_SMS_ANALYZER 12

// Pin definitions (static const for encapsulation)
static const Enum_PinName ALARM_OUTPUT_PIN = PINNAME_RTS;




// الگوهای آژیر قابل تنظیم
static AlarmPattern alarmPatterns[] = {
    [ZONE_MODE_SECURITY]   = {20000, 5000, 2},
    [ZONE_MODE_FIRE]       = {20000, 5000, 2},
    [ZONE_MODE_EMERGENCY]  = {20000, 5000, 2},
    [ZONE_MODE_CHIME]      = {500,   0,    1},
};

// وضعیت آژیر
static bool alarmActive = false;
static AlarmPriority activePriority = ALARM_PRIORITY_NONE;
static u32 alarmStepStart = 0;
static u8 currentRepeat = 0;
static bool alarmOnPhase = false;
static AlarmPattern currentPattern;
static u32 alarmCooldownEnd = 0;
///***********************************************************************
// * STRUCT TYPE DEFINITIONS
//************************************************************************/

///***********************************************************************
// * FUNCTION DECLARATIONS
//************************************************************************/

///***********************************************************************
// * GLOBAL DATA DEFINITIONS
//************************************************************************/

///***********************************************************************
// * MACRO FUNCTION DEFINITIONS
//************************************************************************/


/*****************************************************************************
 * FUNCTION
 *  proc_main_task
 *
 * DESCRIPTION
 *  Entry function of this example.
 *
 * PARAMETERS
 *  <iTaskID>  Task ID
 *
 * RETURNS
 *  VOID
 *
 * NOTE
 *  1. This is the entrance to application
 *****************************************************************************/
void proc_main_task(s32 iTaskID)
{
    s32 iResult = 0;
    ST_MSG taskMsg;

    //Register & open UART port
    InitSerialPort();

    APP_DEBUG("OpenCPU: Burglar Alarm\r\n");
    APP_DEBUG("<-- Ver:0.1 -->\r\n");

    load_device_config();

    g_sms_mutex_id = Ql_OS_CreateMutex("SMS_Mutex");

    // START MESSAGE LOOP OF THIS TASK
    while (TRUE)
    {
        s32 i = 0;

        Ql_memset(&taskMsg, 0x0, sizeof(ST_MSG));
        Ql_OS_GetMessage(&taskMsg);
        switch (taskMsg.message)
        {
			case MSG_ID_RIL_READY:
			{
				APP_DEBUG("<-- RIL is ready -->\r\n");
				Ql_RIL_Initialize(); // MUST call this function

				for(i = 0; i < CON_SMS_BUF_MAX_CNT; i++)
				{
					ConSMSBuf_ResetCtx(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,i);
				}

				get_imei();

				break;
			}
			case MSG_ID_URC_INDICATION:
				switch (taskMsg.param1)
				{
					case URC_SYS_INIT_STATE_IND:
					{
						APP_DEBUG("<-- Sys Init Status %d -->\r\n", taskMsg.param2);
						if (SYS_STATE_SMSOK == taskMsg.param2)
						{
							APP_DEBUG("\r\n<-- SMS module is ready -->\r\n");
							APP_DEBUG("\r\n<-- Initialize SMS-related options -->\r\n");
							iResult = SMS_Initialize();
							if (!iResult)
							{
								APP_DEBUG("Fail to initialize SMS\r\n");
							}
							else
							{
//								if(SendSMS_Safe(ascii_to_utf16_hex(zones[0].name), phone[0].number, LNG_FA)){
//									APP_DEBUG("Message delivered.\r\n");
//								}
//								else{
//									APP_DEBUG("Failed to send message.\r\n");
//								}
							}
						}
						break;
					}
				case URC_SIM_CARD_STATE_IND:
					{
						APP_DEBUG("\r\n<-- SIM Card Status:%d -->\r\n", taskMsg.param2);
					}
					break;

				case URC_GSM_NW_STATE_IND:
					{
						APP_DEBUG("\r\n<-- GSM Network Status:%d -->\r\n", taskMsg.param2);
						break;
					}

				case URC_GPRS_NW_STATE_IND:
					{
						APP_DEBUG("\r\n<-- GPRS Network Status:%d -->\r\n", taskMsg.param2);
						break;
					}

				case URC_CFUN_STATE_IND:
					{
						APP_DEBUG("\r\n<-- CFUN Status:%d -->\r\n", taskMsg.param2);
						break;
					}

				case URC_COMING_CALL_IND:
					{
						// Here, the program demonstrates how to hang up the incoming call and call back.
						s32 callState;
						ST_ComingCall* pComingCall = (ST_ComingCall*)taskMsg.param2;
						APP_DEBUG("<-- Coming call..., number:%s, type:%d -->\r\n", pComingCall->phoneNumber, pComingCall->type);

						// Hang up the incoming call
						bool ret = RIL_Telephony_Hangup();
						if (RIL_AT_SUCCESS == ret)
						{
							APP_DEBUG("<-- Hang up the coming call -->\r\n");
						} else {
							APP_DEBUG("<-- Fail to hang up the coming call -->\r\n");
						}

						// Call back the number
						ret = RIL_Telephony_Dial(0, pComingCall->phoneNumber, &callState);
						if (RIL_AT_SUCCESS == ret && CALL_STATE_OK == callState)
						{
							APP_DEBUG("<-- Calling back... -->\r\n");
						}
						else if (RIL_AT_SUCCESS == ret)
						{
							APP_DEBUG("<-- Fail to call back, callState=%d-->\r\n", callState);
						} else {
							APP_DEBUG("<--RIL_Telephony_Dial() failed , ret =%d  -->",ret);
						}
						break;
				   }

				case URC_NEW_SMS_IND:
					// SMS Reception Handler (typically in URC_NEW_SMS_IND case)
					{
						SmsData extractedSms;  // Temporary storage for parsed SMS

						// Extract SMS details from module storage using RIL SMS API
						// Parameters:
						//   taskMsg.param2 = SMS index in module memory (SM storage)
						//   &extractedSms  = output structure
						//   TRUE           = auto-delete after read (set FALSE to preserve)
						if (GetSMSDetails((taskMsg.param2), &extractedSms, TRUE)) {

							// Convert message from GSM 7-bit default alphabet to UTF-16 hex
							// Required because:
							//   - Persian/Arabic SMS use UCS2 encoding
							//   - Quectel stores raw hex bytes that need ASCII representation
							ConvertAsciiCodes(extractedSms.message, CON_SMS_SEG_MAX_BYTE);

							// Thread-safe enqueue to circular buffer
							// - Prevents data loss during rapid SMS bursts
							// - SmsQueue uses volatile counters for cooperative RTOS safety
							if (SmsQueue_Push(&extractedSms)) {
								APP_DEBUG("[MAIN] SMS queued (total: %d)\r\n", SmsQueue_Count());

								// Notify analyzer task using system message
								// Critical parameters:
								//   3 = task_id from TASK_ITEM(proc_sms_analyzer_task, 3, ...)
								//   MSG_ID_SMS_AVAILABLE = custom message ID (0x55AA recommended)
								//   0,0 = unused parameters (MC60 only uses first 2 params)
								Ql_OS_SendMessage(3, MSG_ID_SMS_AVAILABLE, 0, 0);
							}
							else {
								// Queue full handling (4-entry queue in typical implementation)
								// Options:
								//   a) Drop SMS (current - safe for non-critical systems)
								//   b) Store in UFS (requires file operations - 4K+ stack)
								//   c) Increase SMS_QUEUE_SIZE in sms_queue.h
								APP_DEBUG("[MAIN] SMS queue full! Dropping SMS.\r\n");
							}
						}
					}
				case URC_MODULE_VOLTAGE_IND:
					{
						APP_DEBUG("\r\n<-- VBatt Voltage Ind: type=%d\r\n", taskMsg.param2);
						break;
					}

				default:
					break;
				}
				break;

			default:
				break;
        }
    }
}

/**
 * @brief Initializes GPIOs required for zone monitoring.
 *
 * - ZONE_SENSOR_PIN: input, pull-up (active-low sensor)
 * - STATUS_OUTPUT_PIN: output, initial LOW, pull-up (optional for LED/relay)
 */
static void GPIO_Program(void)
{
	APP_DEBUG_TRACE;

	Enum_PinLevel level;

    // Initialize sensor input (active-low)
	for (u8 i = 0; i < ZONE_COUNT; i++) {
		Ql_GPIO_Init(zones[i].pin, PINDIRECTION_IN, PINLEVEL_HIGH, PINPULLSEL_PULLUP);
		APP_DEBUG("[GPIO] zones[%u].pin configured as GPIO INPUT with PULL-UP\r\n", i);

		level = Ql_GPIO_GetLevel(zones[i].pin);
		APP_DEBUG("[GPIO] zones[%u].pin pin level = %d (0=LOW, 1=HIGH)\r\n", i, level);
	}

    // Initialize status output
    Ql_GPIO_Init(ALARM_OUTPUT_PIN, PINDIRECTION_OUT, PINLEVEL_LOW, PINPULLSEL_PULLUP);
    APP_DEBUG("<-- ALARM_OUTPUT_PIN initialized as OUTPUT (initial LOW, pull-up) -->\r\n");

    APP_DEBUG("[GPIO] GPIO direction [%s]: %d\r\n", "ALARM_OUTPUT_PIN", Ql_GPIO_GetDirection(ALARM_OUTPUT_PIN));
    APP_DEBUG("[GPIO] GPIO level [%s]: %d\r\n\r\n", "ALARM_OUTPUT_PIN", Ql_GPIO_GetLevel(ALARM_OUTPUT_PIN));
}

bool isTriggered(u8 i, u32 now) {
    // اگر Zone به صورت Normally Open تعریف شده باشد
    if (zones[i].normal_state == ZONE_NORMALLY_OPEN) {
        return (Ql_GPIO_GetLevel(zones[i].pin) == PINLEVEL_LOW);
    }
    // اگر Zone به صورت Normally Closed تعریف شده باشد
    else if (zones[i].normal_state == ZONE_NORMALLY_CLOSED) {
        return (Ql_GPIO_GetLevel(zones[i].pin) == PINLEVEL_HIGH);
    }
    return false;
}


// شروع آژیر
void StartAlarm(ZoneMode mode) {
    currentPattern = alarmPatterns[mode];
    alarmActive = true;
    activePriority = (mode == ZONE_MODE_CHIME) ? ALARM_PRIORITY_CHIME : ALARM_PRIORITY_HIGH;
    alarmStepStart = Ql_GetMsSincePwrOn();
    currentRepeat = 0;
    alarmOnPhase = true;

    Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_HIGH);

    // اگر آژیر سطح بالا باشد، cooldown 10 دقیقه‌ای فعال شود
    if (activePriority == ALARM_PRIORITY_HIGH) {
        alarmCooldownEnd = alarmStepStart + (10 * 60 * 1000);
    }
}

// بررسی وضعیت آژیر (غیرمسدودکننده)
void CheckAlarm(void) {
    if (!alarmActive) return;

    u32 now = Ql_GetMsSincePwrOn();

    if (alarmOnPhase) {
        if (now - alarmStepStart >= currentPattern.onTimeMs) {
            Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_LOW);
            alarmOnPhase = false;
            alarmStepStart = now;
        }
    } else {
        if (now - alarmStepStart >= currentPattern.offTimeMs) {
            currentRepeat++;
            if (currentRepeat >= currentPattern.repeatCount) {
                alarmActive = false;
                activePriority = ALARM_PRIORITY_NONE;
            } else {
                Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_HIGH);
                alarmOnPhase = true;
                alarmStepStart = now;
            }
        }
    }
}

// توقف دستی آژیر
void StopAlarm(void) {
    Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_LOW);
    alarmActive = false;
    activePriority = ALARM_PRIORITY_NONE;
}

//void ArmSystem(void) {
//    sysState = SYSTEM_ARMING;
//    armingStartTime = Ql_GetMsSincePwrOn();
//    APP_DEBUG("[INFO] System arming... delay %d ms\r\n", ARMING_DELAY_MS);
//}
//
//void DisarmSystem(void) {
//    sysState = SYSTEM_DISARMED;
//    StopAlarm();
//    APP_DEBUG("[INFO] System disarmed.\r\n");
//}

////static SystemState sysState = SYSTEM_DISARMED;
//static u32 armingStartTime = 0;
//static const u32 ARMING_DELAY_MS = 30000; // 30 ثانیه قابل تنظیم


/**
 * @brief Zone monitoring: one SMS per 30s window, only if sensor is active at window end.
 *
 * Behavior:
 * - First activation → immediate SMS.
 * - Then, no SMS for exactly 30s — regardless of sensor activity.
 * - At 30s mark: if sensor is ACTIVE → send SMS and restart 30s window.
 * - Supports: door (magnet), smoke, PIR — all active-LOW.
 */
void proc_zone_task(s32 iTaskID)
{
    Ql_Sleep(3000);

    GPIO_Program();

    // --- State for TWO zones (same as your single-zone logic) ---
    static u32 nextAllowedTime = 0;
    static u32 lastDebounce[ZONE_COUNT] = {0};
    static bool isStableActive[ZONE_COUNT] = {false};

    const u32 COOLDOWN_MS = 30000;
    const u32 DEBOUNCE_MS = 3000;

    while (TRUE) {
    	u32 now = Ql_GetMsSincePwrOn();
    	bool anyActive = false;

//    	if(now - armingStartTime >= ARMING_DELAY_MS){
			for (u8 i = 0; i < ZONE_COUNT; i++) {
				if (isTriggered(i, now)) {
					if (!isStableActive[i] && (now - lastDebounce[i]) > DEBOUNCE_MS) {
						isStableActive[i] = true;
						anyActive = true;
						APP_DEBUG("<-- anyActive = true -->\r\n");
					}
				} else {
					lastDebounce[i] = now;
				}
			}
//    	}

    	CheckAlarm();

        // --- Send aggregated SMS every 30s, ONLY if at least one is active ---
        if (now >= nextAllowedTime && anyActive) {
            char msg[512];
            int len = Ql_sprintf(msg, ascii_to_utf16_hex(" اخطار "));

            for (u8 i = 0; i < ZONE_COUNT; i++) {
                if (isStableActive[i]) {
                    // انتخاب متن هشدار بر اساس mode
                    switch (zones[i].mode) {
                        case ZONE_MODE_BYPASSABLE:
                        case ZONE_MODE_SECURITY:
                        case ZONE_MODE_24H:
                            len += Sy_slprintf_fix(msg + len, sizeof(msg) - len, LNG_FA, "\r\nسرقت در ");
                            break;

                        case ZONE_MODE_FIRE:
                            len += Sy_slprintf_fix(msg + len, sizeof(msg) - len, LNG_FA, "\r\nآتش سوزی در ");
                            break;

                        case ZONE_MODE_EMERGENCY:
                            len += Sy_slprintf_fix(msg + len, sizeof(msg) - len, LNG_FA, "\r\nوضعیت اضطراری در ");
                            break;

                        default:
                            isStableActive[i] = false;
                            continue;
                    }

                    // اضافه کردن نام زون
                    len += Sy_slprintf_fix(msg + len, sizeof(msg) - len, LNG_FA, zones[i].name);

                    // بعد از گزارش، وضعیت پایدار false شود
                    isStableActive[i] = false;
                }
            }

            if (SendSMS_Safe(msg, phone[0].number, LNG_FA)) {
                APP_DEBUG("[ALERT] SMS sent at %ums.\r\n", now);
            }

            // Block next for 30s
            nextAllowedTime = now + COOLDOWN_MS;
        }

        Ql_Sleep(20);
    }
}

/**
 * @brief SMS Analyzer Task - Processes incoming SMS messages from queue
 * @note  This task runs cooperatively in Quectel OpenCPU (non-preemptive RTOS)
 * @param iTaskID: Task ID assigned by system (e.g., 3 for sms_analyzer_task_id)
 *
 * Key behaviors:
 * - Blocks on Ql_OS_GetMessage() when queue is empty (yields CPU)
 * - Processes ALL messages in queue on each wake-up (avoids missing messages)
 * - Uses circular buffer queue (SmsQueue) for reliable FIFO processing
 */
void proc_sms_analyzer_task(s32 iTaskID)
{
    ST_MSG msg;          // Message structure for OpenCPU messaging system
    SmsData sms;         // SMS data container (sender, time, message)

    // Log task startup with its runtime ID (useful for debugging priority issues)
    APP_DEBUG("[ANALYZER %d] Started — waiting for SMS...\r\n", iTaskID);

    while (TRUE) {
        // BLOCKING CALL: Suspends task until message arrives
        // - Critical for power efficiency in embedded systems
        // - Task yields CPU to higher-priority tasks during wait
        Ql_OS_GetMessage(&msg);

       APP_DEBUG_TRACE;

        // Process ALL queued SMS messages in this cycle
        // Why while() loop? Prevents message starvation if multiple SMS arrive rapidly
        while (SmsQueue_Pop(&sms)) {
            APP_DEBUG("\r\n[ANALYZER] Processing SMS #%d\r\n", SmsQueue_Count() + 1);
            APP_DEBUG("From: %s\r\n", sms.senderNumber);
            APP_DEBUG("Time: %s\r\n", sms.dateTime);
            APP_DEBUG("Msg:  [%s]\r\n", sms.message);

            // SMS Content Analysis Logic
            // Note: Messages are pre-converted to UTF-16 hex format (e.g., "063306440627")

            // Method 1: Dynamic conversion (flexible but CPU-intensive)
            // - Converts Persian string "رمز دوم" to UTF-16 hex at runtime
            // - Requires sufficient stack space (avoid in deep call chains)
            if (Ql_strstr(sms.message, ascii_to_utf16_hex("رمز دوم"))) {
                APP_DEBUG("Test command detected.\r\n");

				if(SendSMS_Safe(ascii_to_utf16_hex("🔑 رمز دوم ثبت شد."), phone[0].number, LNG_FA)){
					APP_DEBUG("Message delivered.\r\n");
				}
				else{
					APP_DEBUG("Failed to send message.\r\n");
				}
            }
        }
        // Returns to blocking state when queue is empty
        // Next iteration waits for new MSG_ID_SMS_AVAILABLE notification
    }
}

#endif  // __OCPU_RIL_SUPPORT__ && __OCPU_RIL_SMS_SUPPORT__
#endif  // __EXAMPLE_SMS__

