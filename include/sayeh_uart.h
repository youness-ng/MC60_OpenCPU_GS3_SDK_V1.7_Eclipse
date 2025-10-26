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

///***********************************************************************
// * MACRO DEFINITIONS
//************************************************************************/

/**
 * @brief Size of the UART receive buffer.
 */
#define SERIAL_RX_BUFFER_LEN 4100

/**
 * @brief Debug print macro.
 *
 * Formats and sends debug messages via UART or trace port.
 */
#define DEBUG_ENABLE 1
#if DEBUG_ENABLE > 0
#define DEBUG_PORT  UART_PORT1
#define DBG_BUF_LEN   4100
static char DBG_BUFFER[DBG_BUF_LEN];
#define APP_DEBUG(FORMAT,...) {\
    Ql_memset(DBG_BUFFER, 0, DBG_BUF_LEN);\
    Ql_sprintf(DBG_BUFFER,FORMAT,##__VA_ARGS__); \
    if (UART_PORT2 == (DEBUG_PORT)) \
    {\
        Ql_Debug_Trace(DBG_BUFFER);\
    } else {\
        Ql_UART_Write((Enum_SerialPort)(DEBUG_PORT), (u8*)(DBG_BUFFER), Ql_strlen((const char *)(DBG_BUFFER)));\
    }\
}
#else
#define APP_DEBUG(FORMAT,...)
#endif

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
