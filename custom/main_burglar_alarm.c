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
//#include "device_load_config.h"
#include "main_burglar_alarm.h"
#include "sayeh_uart.h"
#include "sayeh_sms.h"
#include "sayeh_ufs.h"
//#include "sayeh_fota.h"
#include "device_load_config.h"
#include "sayeh_text_parser.h"

#if (defined(__OCPU_RIL_SUPPORT__) && defined(__OCPU_RIL_SMS_SUPPORT__))

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/

#define TASK_ID_SMS_ANALYZER 12

// Configurable parameters
#define DEBOUNCE_THRESHOLD_MS   (100U)    /**< Minimum stable LOW time to trigger */
#define ALERT_COOLDOWN_MS       (30000U)  /**< Minimum time between SMS alerts (1 min) */
#define TASK_LOOP_DELAY_MS      (20U)     /**< Polling interval */

// Pin definitions (static const for encapsulation)
static const Enum_PinName ALARM_OUTPUT_PIN = PINNAME_RTS;

typedef struct {
    Enum_PinName pin;     // پین سنسور
    const char* name;     // نام زون (خانه، انبار، ...)
} ZoneInfo;

// تعریف زون‌ها
#define ZONE_COUNT 2
static const ZoneInfo zones[] = {
    { PINNAME_PCM_CLK, "خانه"},
    { PINNAME_PCM_OUT, "انبار"}
};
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





/**
 * @brief Initializes GPIOs required for zone monitoring.
 *
 * - ZONE_SENSOR_PIN: input, pull-up (active-low sensor)
 * - STATUS_OUTPUT_PIN: output, initial LOW, pull-up (optional for LED/relay)
 */
static void GPIO_Program(void)
{
    // Initialize sensor input (active-low)
	for (u8 i = 0; i < ZONE_COUNT; i++) {
		Ql_GPIO_Init(zones[i].pin, PINDIRECTION_IN, PINLEVEL_HIGH, PINPULLSEL_PULLUP);
		APP_DEBUG("<-- %s configured as GPIO INPUT with PULL-UP -->\r\n", zones[i].pin);

		Enum_PinLevel level = Ql_GPIO_GetLevel(zones[i].pin);
		APP_DEBUG("%s pin level = %d (0=LOW, 1=HIGH)\r\n", zones[i].pin, level);
	}

    // Initialize status output
    Ql_GPIO_Init(ALARM_OUTPUT_PIN, PINDIRECTION_OUT, PINLEVEL_LOW, PINPULLSEL_PULLUP);
    APP_DEBUG("<-- %s initialized as OUTPUT (initial LOW, pull-up) -->\r\n", "STATUS_PIN");

    APP_DEBUG("GPIO direction [%s]: %d\r\n", "STATUS_PIN", Ql_GPIO_GetDirection(ALARM_OUTPUT_PIN));
    APP_DEBUG("GPIO level [%s]: %d\r\n\r\n", "STATUS_PIN", Ql_GPIO_GetLevel(ALARM_OUTPUT_PIN));
}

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
    GPIO_Program();

    // --- State for TWO zones (same as your single-zone logic) ---
    static u32 nextAllowedTime = 0;
    static u32 lastDebounce[ZONE_COUNT] = {0};
    static bool isStableActive[ZONE_COUNT] = {false};

    const u32 COOLDOWN_MS = 30000;
    const u32 DEBOUNCE_MS = 100;

    while (TRUE) {
    	u32 now = Ql_GetMsSincePwrOn();
    	bool anyActive = false;

        for (u8 i = 0; i < ZONE_COUNT; i++) {
			if (Ql_GPIO_GetLevel(zones[i].pin)  == PINLEVEL_LOW) {
				if (!isStableActive[i] && (now - lastDebounce[i]) > DEBOUNCE_MS) {
					isStableActive[i] = true;
					anyActive = true;
				}
			} else {
//				if (isStableActive[i] && (now - lastDebounce[i]) > DEBOUNCE_MS) {
//					isStableActive[i] = false;
//				}
				lastDebounce[i] = now;
			}
        }

        // --- Send aggregated SMS every 30s, ONLY if at least one is active ---
        if (now >= nextAllowedTime && anyActive) {
            char msg[512];
            int len = Ql_sprintf(msg, ascii_to_utf16_hex("⚠️ اخطار "));

            for (u8 i = 0; i < ZONE_COUNT; i++) {
            	if (isStableActive[i]){
            		len += Sy_slprintf_fix(msg + len,sizeof(msg) - len ,LNG_FA,"\r\nسرقت در ");
            		len += Sy_slprintf_fix(msg + len,sizeof(msg) - len ,LNG_FA,zones[i].name);
            		isStableActive[i] = false;
            	}
            }

            if (SendSMS_Safe(msg, phone[0].number, LNG_FA)) {
                APP_DEBUG("[ALERT] SMS sent at %ums.\r\n", now);
            }

            // Pulse output
            Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_HIGH);
            Ql_Sleep(500);
            Ql_GPIO_SetLevel(ALARM_OUTPUT_PIN, PINLEVEL_LOW);

            // Block next for 30s
            nextAllowedTime = now + COOLDOWN_MS;
        }

        Ql_Sleep(20);
    }
}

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

    device_load_config();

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
                device_load_config();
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
//							if(SendSMS_Safe(ascii_to_utf16_hex("🏠 دستگاه روشن شد."), phone[0].number, LNG_FA)){
//								APP_DEBUG("Message delivered.\r\n");
//							}
//							else{
//								APP_DEBUG("Failed to send message.\r\n");
//							}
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
                            APP_DEBUG("[MAIN] ✅ SMS queued (total: %d)\r\n", SmsQueue_Count());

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
                            APP_DEBUG("[MAIN] ⚠️ SMS queue full! Dropping SMS.\r\n");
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

        APP_DEBUG("[ANALYZER] msg\r\n");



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

