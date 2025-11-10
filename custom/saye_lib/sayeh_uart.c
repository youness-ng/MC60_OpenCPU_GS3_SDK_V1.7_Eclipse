/**
 * @file sayeh_uart.c
 * @brief UART command handler for burglar alarm application.
 *
 * This module initializes UART1 and processes incoming commands
 * such as "Save:" (to persist data) and "start fota=" (to trigger FOTA).
 *
 * @author Naderi
 */

#include "sayeh_uart.h"

// Standard Quectel OpenCPU libraries
#include "ql_stdlib.h"
#include "ql_error.h"
#include "ql_trace.h"
#include "ql_uart.h"

// RIL modules (only those actually used)
#include "ril.h"
#include "ril_sms.h"
#include "ril_telephony.h"
#include "ril_system.h"
#include "ql_gprs.h"

// Custom modules
#include "main_burglar_alarm.h"
#include "sayeh_ufs.h"
#include "sayeh_fota.h"
#include "fota_main.h"
#include "sayeh_sms.h"

///***********************************************************************
// * GLOBAL VARIABLES
//************************************************************************/

/**
 * @brief UART receive buffer.
 */
unsigned char m_RxBuf_Uart[SERIAL_RX_BUFFER_LEN];

///***********************************************************************
// * STATIC FUNCTION DECLARATIONS
//************************************************************************/

static s32 ReadSerialPort(Enum_SerialPort port, unsigned char* pBuffer, u32 bufLen);
static void proc_handle(char *pData, s32 len);

///***********************************************************************
// * STATIC FUNCTION DEFINITIONS
//************************************************************************/

/**
 * @brief Processes incoming UART commands.
 *
 * Supported commands:
 * - "Save:..." â†’ saves embedded license text to UFS
 * - "start fota=..." â†’ initiates FOTA upgrade
 *
 * @param pData Pointer to received data
 * @param len   Length of received data
 */
static void proc_handle(char *pData, s32 len) {
#if DEBUG_ENABLE > 0




	if (Ql_strncmp(pData, "Queue", 5) == 0) {

		SmsData extractedSms;
//		if(GetSMSDetails((taskMsg.param2), &extractedSms, TRUE)){

		Sy_strlcpy(extractedSms.message,"062A0633062A0020062F063106CC06270641062A",sizeof(extractedSms.message));

			ConvertAsciiCodes(extractedSms.message,CON_SMS_SEG_MAX_BYTE);

				// ✅ اضافه کردن به صف
				if (SmsQueue_Push(&extractedSms)) {
					APP_DEBUG("[MAIN] ✅ SMS queued (total: %d)\r\n", SmsQueue_Count());

					// ➕ ارسال یک پیام برای بیدار کردن تحلیل‌گر (حتی اگر در حال کار باشد)
					if(Ql_OS_SendMessage(3, 0x55AA, 0, 0)){
						APP_DEBUG("\r\n<--failed!!, Ql_OS_SendMessage-->\r\n");
					}
					else{
						APP_DEBUG("\r\n<--send!!, Ql_OS_SendMessage-->\r\n");
					}
				} else {
					APP_DEBUG("[MAIN] ⚠️ SMS queue full! Dropping SMS.\r\n");
					// می‌توانید SMS را در UFS ذخیره کنید، یا لاگ کنید
				}
//			}

	}


//    if (Ql_strncmp(pData, "Save:", 5) == 0) {
//        APP_DEBUG("Save USART: %s (len=%d)\r\n", array_temp, Ql_strlen(array_temp));
//        save_array_to_ufs(MAIN_CONFIG_FILE, array_temp, Ql_strlen(array_temp));
//    }
//    else if (Ql_strncmp(pData, "start fota=", 11) == 0) {
//        ST_GprsConfig apnCfg;
//        Ql_memset(&apnCfg, 0, sizeof(apnCfg));
//        Ql_memcpy(apnCfg.apnName, APN, Ql_strlen(APN));
//        Ql_memcpy(apnCfg.apnUserId, USERID, Ql_strlen(USERID));
//        Ql_memcpy(apnCfg.apnPasswd, PASSWD, Ql_strlen(PASSWD));
//
//        APP_DEBUG("\r\n<-- URL: %s -->\r\n", APP_BIN_URL);
//        APP_DEBUG("\r\n<-- StartUpgrade: %u -->\r\n", Ql_FOTA_StartUpgrade((u8*)APP_BIN_URL, &apnCfg, NULL));
//    }
#endif
}

/**
 * @brief Reads all available data from a UART port.
 *
 * @param port     UART port identifier
 * @param pBuffer  Buffer to store received data
 * @param bufLen   Size of the buffer
 * @return Total number of bytes read, or negative on error
 */
static s32 ReadSerialPort(Enum_SerialPort port, unsigned char* pBuffer, u32 bufLen)
{
    s32 rdLen = 0;
    s32 rdTotalLen = 0;
    if (NULL == pBuffer || 0 == bufLen)
    {
        return -1;
    }
    Ql_memset(pBuffer, 0x0, bufLen);
    while (1)
    {
        rdLen = Ql_UART_Read(port, pBuffer + rdTotalLen, bufLen - rdTotalLen);
        if (rdLen <= 0)
        {
            break;
        }
        rdTotalLen += rdLen;
    }
    if (rdLen < 0)
    {
        APP_DEBUG("<--Fail to read from port[%d]-->\r\n", port);
        return -99;
    }
    return rdTotalLen;
}

///***********************************************************************
// * CALLBACK & PUBLIC FUNCTION DEFINITIONS
//************************************************************************/

/**
 * @brief UART event callback handler.
 */
void CallBack_UART_Hdlr(Enum_SerialPort port, Enum_UARTEventType msg, bool level, void* customizedPara)
{
    switch (msg)
    {
    case EVENT_UART_READY_TO_READ:
        {
            s32 totalBytes = ReadSerialPort(port, m_RxBuf_Uart, sizeof(m_RxBuf_Uart));
            if (totalBytes > 0)
            {
#if DEBUG_ENABLE > 0
                proc_handle((char*)m_RxBuf_Uart, totalBytes);
#endif
            }
            break;
        }
    case EVENT_UART_READY_TO_WRITE:
        break;
    default:
        break;
    }
}

/**
 * @brief Initializes and opens UART1 for command input.
 */
void InitSerialPort(void)
{
    s32 iResult = 0;
    iResult = Ql_UART_Register(UART_PORT1, CallBack_UART_Hdlr, NULL);
    if (iResult != QL_RET_OK)
    {
        Ql_Debug_Trace("Fail to register UART port[%d]:%d\r\n", UART_PORT1, iResult);
    }

    iResult = Ql_UART_Open(UART_PORT1, 115200, FC_NONE);
    if (iResult != QL_RET_OK)
    {
        Ql_Debug_Trace("Fail to open UART port[%d], baud rate:115200, FC_NONE\r\n", UART_PORT1);
    }
}
