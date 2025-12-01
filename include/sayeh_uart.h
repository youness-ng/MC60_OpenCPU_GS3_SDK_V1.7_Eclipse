/**
 * @file sayeh_uart.h
 * @brief UART interface for command handling in burglar alarm application.
 *
 * Declares UART buffer, initialization function, and debug utilities.
 *
 * @author Naderi
 */

#ifndef __SAYEH_UART_H__
#define __SAYEH_UART_H__

#include "ql_type.h"   // For u8, u32, Enum_SerialPort, etc.
#include "ril.h"       // For UART_PORT1, Ql_UART_Write, etc.
#include "ql_uart.h"

///***********************************************************************
// * MACRO DEFINITIONS
//************************************************************************/

/**
 * @brief Size of the UART receive buffer.
 */
#define SERIAL_RX_BUFFER_LEN 1024

/**
 * @brief Debug print macro.
 *
 * Formats and sends debug messages via UART or trace port.
 */
#define DEBUG_ENABLE 1
#if DEBUG_ENABLE > 0
#define DEBUG_PORT  UART_PORT1
#define DBG_BUF_LEN   512
static char DBG_BUFFER[DBG_BUF_LEN];

//Ql_sprintf(DBG_BUFFER, "[%s:%d] " FORMAT, __FILE__, __LINE__, ##__VA_ARGS__); \

#define APP_DEBUG(FORMAT, ...) do { \
	Ql_snprintf(DBG_BUFFER, DBG_BUF_LEN, FORMAT, ##__VA_ARGS__); \
    u32 len = Ql_strlen(DBG_BUFFER); \
    if (len >= DBG_BUF_LEN) { \
        len = DBG_BUF_LEN - 1; \
    } \
	Ql_UART_Write((Enum_SerialPort)(DEBUG_PORT), (u8*)DBG_BUFFER, len); \
} while(0)
#else
#define APP_DEBUG(FORMAT, ...)
#endif

#define APP_DEBUG_TRACE APP_DEBUG("\r\n[%s] [%s:%d] >\r\n", __FUNCTION__, __FILE__, __LINE__)

///***********************************************************************
// * EXTERNAL GLOBAL VARIABLES
//************************************************************************/

/**
 * @brief Global UART receive buffer.
 */
extern unsigned char m_RxBuf_Uart[SERIAL_RX_BUFFER_LEN];

///***********************************************************************
// * FUNCTION DECLARATIONS
//************************************************************************/

/**
 * @brief Initializes and opens UART1 for command input.
 */
void InitSerialPort(void);

#endif // __SAYEH_UART_H__
