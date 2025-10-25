/*
 * main_burglar_alarm.c

 *
 *  Created on: Sep 23, 2025
 *      Author: Naderi
 */


#define  __Burglar_Alarm__
#ifdef __Burglar_Alarm__


#include "main_burglar_alarm.h"
#include "sayeh_sms.h"

#include "ril.h"
#include "ril_util.h"
#include "ril_sms.h"
#include "ril_telephony.h"
#include "ril_system.h"
#include "ql_stdlib.h"
#include "ql_error.h"
#include "ql_trace.h"
#include "ql_uart.h"
#include "ql_system.h"
#include "ql_memory.h"
#include "ql_timer.h"

#if (defined(__OCPU_RIL_SUPPORT__) && defined(__OCPU_RIL_SMS_SUPPORT__))



///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/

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




static void CallBack_UART_Hdlr(Enum_SerialPort port, Enum_UARTEventType msg, bool level, void* customizedPara)
{
}
static void InitSerialPort(void)
{
    s32 iResult = 0;

    //Register & Open UART port
    iResult = Ql_UART_Register(UART_PORT1, CallBack_UART_Hdlr, NULL);
    if (iResult != QL_RET_OK)
    {
        Ql_Debug_Trace("Fail to register UART port[%d]:%d\r\n",UART_PORT1);
    }

    iResult = Ql_UART_Open(UART_PORT1, 115200, FC_NONE);
    if (iResult != QL_RET_OK)
    {
        Ql_Debug_Trace("Fail to open UART port[%d], baud rate:115200, FC_NONE\r\n", UART_PORT1);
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

    APP_DEBUG("OpenCPU: SMS Example\r\n");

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
							APP_DEBUG(SendSMS(Text_FA, OWNER_PHONE_NUMBER, LNG_FA)
									? "Message delivered.\r\n"
									: "Failed to send message.\r\n");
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
                    ST_ComingCall* pComingCall = (ST_ComingCall*)(taskMsg.param2);
                    APP_DEBUG("\r\n<-- Coming call, number:%s, type:%d -->\r\n", pComingCall->phoneNumber, pComingCall->type);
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

