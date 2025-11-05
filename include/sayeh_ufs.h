/**
 * @file sayeh_ufs.h
 * @brief Persistent storage interface using UFS (Universal Flash Storage).
 *
 * This header declares functions and global variables for saving and loading
 * application data to/from the module's internal flash file system.
 *
 * @author Naderi
 */

#ifndef __SAYEH_UFS_H__
#define __SAYEH_UFS_H__

#include "ql_type.h"  // For u32, s32, etc.
#include "ril.h"      // For APP_DEBUG macro and RIL types


///***********************************************************************
// * MACRO DEFINITIONS
//************************************************************************/

#define MAIN_CONFING_FILE			"main_config.dat"
#define REMOTE_CONFING_FILE 		"remote_config.dat"
#define ZONE_CONFING_FILE			"zone_config.dat"
#define ACCESSORIES_CONFING_FILE	"accessories_config.dat"

///***********************************************************************
// * EXTERNAL GLOBAL VARIABLES
//************************************************************************/

extern char Buffer_Temp[5000];          /**< Global buffer for dynamic data (e.g., SMS content). */
extern u32 array_len;                   /**< Current length of data in @ref array. */
extern const char array_temp[5000];     /**< Embedded static text (e.g., license notice). */

///***********************************************************************
// * FUNCTION DECLARATIONS
//************************************************************************/

/**
 * @brief Saves a block of data to a file in UFS.
 *
 * @param[in] file_path Path to the target file (e.g., "alarm_data.dat")
 * @param[in] data      Pointer to source data buffer
 * @param[in] data_len  Number of bytes to write
 * @return true on success, false on failure
 */
extern bool save_array_to_ufs(const char* file_path, const char* data, u32 data_len);

/**
 * @brief Loads data from a UFS file into a buffer.
 *
 * @param[in]  file_path   Path to source file
 * @param[out] buffer      Destination buffer
 * @param[in]  buffer_size Size of destination buffer (max bytes to read)
 * @return true on success, false on failure or file not found
 */
extern bool load_array_from_ufs(const char* file_path, char* buffer, u32 buffer_size);

#endif // __SAYEH_UFS_H__
