/**
 * @file sayeh_ufs.c
 * @brief Persistent storage utilities using UFS (Universal Flash Storage).
 *
 * This module provides functions to save and load binary/text data
 * to/from the module's internal flash file system (UFS).
 *
 * @author Naderi
 */

#include "sayeh_ufs.h"

// Quectel OpenCPU standard libraries
#include "ql_stdlib.h"
#include "ql_error.h"
#include "ql_trace.h"
#include "ql_fs.h"

// Custom modules
#include "main_burglar_alarm.h"
//#include "sayeh_fota.h"
#include "sayeh_uart.h"

// RIL modules (only if needed by FOTA or other dependencies)
#include "ril.h"
#include "ril_sms.h"
#include "ril_telephony.h"
#include "ril_system.h"
#include "ql_gprs.h"
#include "ql_uart.h"

///***********************************************************************
// * GLOBAL DATA DEFINITIONS
//************************************************************************/

/**
 * @brief Global buffer for storing dynamic data (e.g., received SMS).
 */
char array[5000];

/**
 * @brief Length of data currently stored in @ref array.
 */
u32 array_len = 0;

/**
 * @brief Constant license/disclaimer text embedded in firmware.
 *
 * Used for demonstration or backup purposes.
 */
const char array_temp[5000] = "QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. QUECTEL OFFERS THE INFORMATION AS A SERVICE TO ITS CUSTOMERS. THE INFORMATION PROVIDED IS BASED UPON CUSTOMERS REQUIREMENTS. QUECTEL MAKES EVERY EFFORT TO ENSURE THE QUALITY OF THE INFORMATION IT MAKES AVAILABLE. QUECTEL DOES NOT MAKE ANY WARRANTY AS TO THE INFORMATION CONTAINED HEREIN, AND DOES NOT ACCEPT ANY LIABILITY FOR ANY INJURY, LOSS OR DAMAGE OF ANY KIND INCURRED BY USE OF OR RELIANCE UPON THE INFORMATION. ALL INFORMATION SUPPLIED HEREIN IS SUBJECT TO CHANGE WITHOUT PRIOR NOTICE. End";

///***********************************************************************
// * FUNCTION DEFINITIONS
//************************************************************************/

/**
 * @brief Saves a block of data to a file in UFS.
 *
 * @param[in] file_path Path to the target file (e.g., "LICENSE.DAT")
 * @param[in] data      Pointer to data buffer
 * @param[in] data_len  Number of bytes to write
 * @return true on success, false on failure
 */
bool save_array_to_ufs(const char* file_path, const char* data, u32 data_len) {
    s32 handle = Ql_FS_Open(file_path, QL_FS_CREATE_ALWAYS);
    if (handle < 0) {
        APP_DEBUG("UFS: Open failed (%d)\r\n", handle);
        return false;
    }

    u32 written = 0;
    s32 ret = Ql_FS_Write(handle, (u8*)data, data_len, &written);
    Ql_FS_Close(handle);

    if (ret == QL_RET_OK && written == data_len) {
        APP_DEBUG("UFS: Saved %d bytes\r\n", written);
        return true;
    } else {
        APP_DEBUG("UFS: Write failed (ret=%d, written=%d)\r\n", ret, written);
        return false;
    }
}

/**
 * @brief Loads data from a UFS file into a buffer.
 *
 * @param[in]  file_path   Path to source file
 * @param[out] buffer      Destination buffer
 * @param[in]  buffer_size Size of destination buffer (max bytes to read)
 * @return true on success, false on failure or file not found
 */
bool load_array_from_ufs(const char* file_path, char* buffer, u32 buffer_size) {
    s32 handle = Ql_FS_Open(file_path, QL_FS_READ_ONLY);
    if (handle < 0) {
        APP_DEBUG("UFS: File not found\r\n");
        return false;
    }

    u32 read_len = 0;
    s32 ret = Ql_FS_Read(handle, (u8*)buffer, buffer_size - 1, &read_len);
    Ql_FS_Close(handle);

    if (ret == QL_RET_OK && read_len > 0) {
        buffer[read_len] = '\0';
        buffer_size = read_len;
        APP_DEBUG("UFS: Loaded %d bytes\r\n", read_len);
        return true;
    } else {
        APP_DEBUG("UFS: Read failed (ret=%d)\r\n", ret);
        return false;
    }
}




