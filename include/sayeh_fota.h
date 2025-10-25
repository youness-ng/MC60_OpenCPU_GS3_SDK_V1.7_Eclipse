/**
 * @file sayeh_fota.h
 * @brief FOTA (Firmware Over-The-Air) configuration and declarations.
 *
 * This header defines the firmware update URL, APN credentials,
 * and declares FOTA-related functions used in the burglar alarm application.
 *
 * @author Naderi
 */

#ifndef __SAYEH_FOTA_H__
#define __SAYEH_FOTA_H__

#include "ql_type.h"  // For basic types (u8, u32, etc.)
#include "ril.h"      // For RIL types and APP_DEBUG macro

///***********************************************************************
// * FOTA CONFIGURATION MACROS
//************************************************************************/

/**
 * @brief URL of the firmware binary for FOTA update.
 */
#define APP_BIN_URL "http://www.sayehgps.ir/software/amaken/quectel/M66amaken.bin"

/**
 * @brief APN for GPRS connectivity.
 */
#define APN       "mtnirancell"

/**
 * @brief APN username (empty if not required).
 */
#define USERID    ""

/**
 * @brief APN password (empty if not required).
 */
#define PASSWD    ""

/**
 * @brief Maximum length for URL strings.
 */
#define URL_LEN   512

#endif // __SAYEH_FOTA_H__
