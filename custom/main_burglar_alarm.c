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

#include "main_burglar_alarm.h"
#include "sayeh_uart.h"
#include "sayeh_sms.h"
//#include "sayeh_ufs.h"
//#include "sayeh_fota.h"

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

#if (defined(__OCPU_RIL_SUPPORT__) && defined(__OCPU_RIL_SMS_SUPPORT__))

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/
//#pragma arm section zidata = "NVZI",  rwdata = "NVRW"
//char array[CON_SMS_SEG_MAX_BYTE];
//#pragma arm section zidata, rwdata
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

///***********************************************************************
// * FUNCTION DECLARATIONS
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

    APP_DEBUG("OpenCPU: SMS Example\r\n");

    // START MESSAGE LOOP OF THIS TASK
    while (TRUE)
    {
        Ql_memset(&taskMsg, 0x0, sizeof(ST_MSG));
        Ql_OS_GetMessage(&taskMsg);
        switch (taskMsg.message)
        {
        case MSG_ID_RIL_READY:
            {

            	APP_DEBUG("<-- Ver:0.1 -->\r\n");

                APP_DEBUG("<-- RIL is ready -->\r\n");
                // Initialize RIL layer
                Ql_RIL_Initialize();

                // Reset SMS buffer context
                for(s32 i = 0; i < CON_SMS_BUF_MAX_CNT; i++)
                {
                    ConSMSBuf_ResetCtx(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,i);
                }

//                // Load previously saved data from UFS
//				Ql_memset(array, 0, sizeof(array));
//				load_array_from_ufs(PERSISTENT_FILE, array, sizeof(array));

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
							APP_DEBUG("start sms");
							APP_DEBUG(SendSMS(Text_FA, OWNER_PHONE_NUMBER, LNG_FA)
									? "Message delivered.\r\n"
									: "Failed to send message.\r\n");


//							APP_DEBUG("data: %s", array);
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
                {
//                    APP_DEBUG("\r\n<-- New SMS Arrives: index=%d\r\n", taskMsg.param2);
//                    Hdlr_RecvNewSMS((taskMsg.param2), FALSE);

                    u32 smsIndex = 0;
                    SmsData extractedSms;
                    if(GetSMSDetails((taskMsg.param2), &extractedSms, TRUE)){

                    	ConvertAsciiCodes(extractedSms.message,CON_SMS_SEG_MAX_BYTE);

						APP_DEBUG("=== Start ===\r\n");
						APP_DEBUG("senderNumber: %s\r\n", extractedSms.senderNumber);
						APP_DEBUG("dateTime: %s\r\n", extractedSms.dateTime);
						APP_DEBUG("message: %s\r\n", extractedSms.message);
						APP_DEBUG("len: %d\r\n", Ql_strlen(extractedSms.message));
						APP_DEBUG("=== End ===\r\n\r\n");

//						// Save message to global buffer
//						Ql_strncpy(array,extractedSms.message,CON_SMS_SEG_MAX_BYTE);
//						APP_DEBUG("Save message: %s\r\n", array);

                    }

                    break;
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

#endif  // __OCPU_RIL_SUPPORT__ && __OCPU_RIL_SMS_SUPPORT__
#endif  // __EXAMPLE_SMS__

