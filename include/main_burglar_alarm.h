/**
 * @file main_burglar_alarm.h (excerpt)
 * @brief Common definitions and debug utilities for the burglar alarm application.
 *
 * This section defines language settings, boolean aliases (if needed),
 * and a configurable debug print macro.
 */

#ifndef __MAIN_BURGLAR_ALARM_H__
#define __MAIN_BURGLAR_ALARM_H__

#include "ql_type.h"  // For TRUE/FALSE, Enum_SerialPort, u8, etc.
#include "ql_uart.h"
#include "ql_stdlib.h"
#include "ql_trace.h"

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/
#define true	TRUE
#define false	FALSE

///***********************************************************************
// * STRUCT TYPE DEFINITIONS
//************************************************************************/
/**
 * @brief Supported application languages.
 */
typedef enum
{
    LNG_EN = 0,
    LNG_FA = 1
} LanguageSetEnum;

#endif // __MAIN_BURGLAR_ALARM_H__
