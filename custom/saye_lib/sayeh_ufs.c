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
char Buffer_Temp[5000];

/**
 * @brief Length of data currently stored in @ref array.
 */
u32 array_len = 0;

/**
 * @brief Constant license/disclaimer text embedded in firmware.
 *
 * Used for demonstration or backup purposes.
 */
const char array_temp[5000] = "\
	Phone[0].NO: 9379315072  ,Phone[0].Pass: 1234      ,Phone[0].En: 1,\
	Phone[1].NO: 9158052858  ,Phone[1].Pass:           ,Phone[1].En: 0,\
	Phone[2].NO:             ,Phone[2].Pass:           ,Phone[2].En: 0,\
	Phone[3].NO:             ,Phone[3].Pass:           ,Phone[3].En: 0,\
	Second_Pass:12345     ,AlarmBatEn:1,Device_Phone:          ,Android_Ver:0         ,IMEI:869531071911444 ,IP:www.sayehgps.ir                 ,PORT:13421     ,";
//	NameRemote[0]:0031,NameRemote[1]:0032,NameRemote[2]:0033,NameRemote[3]:0034,NameRemote[4]:0035,NameRemote[5]:0036,NameRemote[6]:0037,NameRemote[7]:0038,\
//	Remote[0][0]:209,Remote[0][1]:53,Remote[0][2]:128,Remote[0][3]:5,Remote[1][0]:147,Remote[1][1]:204,Remote[1][2]:16,Remote[1][3]:5,Remote[1][4] = 254,\
//	Remote[2][0]:0,Remote[2][1]:0,Remote[2][2]:0,Remote[2][3]:0,Remote[3][0]:0,Remote[3][1]:0,Remote[3][2]:0,Remote[3][3]:0,\
//	Sim_Charge_Min:20000,PrevCharIrancell:Credit:,NextCharIrancell:IRR,PrevCharAvval:0634064506270020,NextCharAvval:063106CC06270644,GPRS_Pos_n_Times:0,First_Install_Date:1,\
//	SMS_Date:,SMS_PhoneNo:9151236839,\
//	System_Lock_Status:1,Zone_Send_Alarm_NO:1,Zone_Send_Alarm_Time_Value:1200,Zone_Reset_Time_Out_val:6000,\
//	Zone[0].Name:062A062D064206CC0642002006480020062A0648063306390647,Zone[0].Mode:3,Zone[0].Phone_EN:0,Zone[0].Normally:1,Zone[0].Zone_Ineffective:1,Zone[0].SemiActive_Accept:0,\
//	Zone[1].Name:0632064806460020062F0648,Zone[1].Mode:3,Zone[1].Phone_EN:0,Zone[1].Normally:1,Zone[1].Zone_Ineffective:1,Zone[1].SemiActive_Accept:0,\
//	Zone[2].Name:063206480646002006330647,Zone[2].Mode:3,Zone[2].Phone_EN:0,Zone[2].Normally:1,Zone[2].Zone_Ineffective:1,Zone[2].SemiActive_Accept:0,\
//	F[Read_Page_Zones], L[983] > Flash_Data_Read: Zone[3].Name:06320648064600200686064706270631,Zone[3].Mode:0,Zone[3].Phone_EN:0,Zone[3].Normally:1,Zone[3].Zone_Ineffective:1,Zone[3].SemiActive_Accept:0,\
//	F[Read_Page_Zones], L[983] > Flash_Data_Read: Zone[4].Name:0632064806460020067E0646062C,Zone[4].Mode:3,Zone[4].Phone_EN:0,Zone[4].Normally:1,Zone[4].Zone_Ineffective:1,Zone[4].SemiActive_Accept:0,\
//	Accessories[0].Name: 062E06310648062C06CC002006CC06A9,Accessories[0].Phone_EN[0]: 0,Accessories[0].Phone_EN[1]: 0,Accessories[0].Phone_EN[2]: 0,Accessories[0].Phone_EN[3]: 0,\
//	Accessories[1].Name: 062E06310648062C06CC0020062F0648,Accessories[1].Phone_EN[0]: 0,Accessories[1].Phone_EN[1]: 0,Accessories[1].Phone_EN[2]: 0,Accessories[1].Phone_EN[3]: 0,\
//	Accessories[0].Accessory_Enable: 1,Accessories[0].Security: 0,Accessories[0].Kind: 0,Accessories[0].Normally: 0,\
//	Accessories[1].Accessory_Enable: 1,Accessories[1].Security: 0,Accessories[1].Kind: 0,Accessories[1].Normally: 0,\
//	Accessories[0].Time_Enable: 1,Accessories[0].Time_On_Val[0]: 1000,Accessories[0].Time_On_Val[1]: 1000,Accessories[0].Time_On_Val[2]: 1000,\
//	Accessories[1].Time_Enable: 1,Accessories[1].Time_On_Val[0]: 1000,Accessories[1].Time_On_Val[1]: 1000,Accessories[1].Time_On_Val[2]: 1000,\
//	Accessories[0].Time_Off_Val[0]: 1000,Accessories[0].Time_Off_Val[1]: 1000,Accessories[0].Time_Off_Val[2]: 1000,\
//	Accessories[1].Time_Off_Val[0]: 1000,Accessories[1].Time_Off_Val[1]: 1000,Accessories[1].Time_Off_Val[2]: 1000,\
//	";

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




