/**
 * @file device_config.h
 * @brief Persistent device configuration management (loaded from/saved to UFS).
 *
 * Handles parsing and storage of all device settings including:
 * - Authorized phones
 * - Security passwords
 * - Network settings (IP, PORT, IMEI)
 * - Remote control names and commands
 * - Security zones
 * - Accessories configuration
 * - SIM and SMS settings
 */

#ifndef DEVICE_LOAD_CONFIG_H
#define DEVICE_LOAD_CONFIG_H

#include "ql_type.h"
#include <stdbool.h>

// Maximum number of authorized phones supported (array size is 4)
#define MAX_AUTHORIZED_PHONES 4

// Minimum and maximum valid lengths for phone number (exclusive bounds)
#define Number_Phone_Len	12
#define Min_Valid_Phone 	8
#define Max_Valid_Phone		12

// Minimum and maximum valid lengths for password (Min inclusive, Max exclusive)
#define Password_Len		15
#define Min_Valid_Password  4
#define Max_Valid_Password  15

#define Phone_Enable_Len    1
#define Field_Delim_Len     1

#define Phone_Record_Size   (Number_Phone_Len + Password_Len + Phone_Enable_Len + (3 * Field_Delim_Len))
#define Phone_NUMBER_Start(i)    ((i) * Phone_Record_Size + 0)
#define Phone_Password_Start(i)  ((i) * Phone_Record_Size + Max_Valid_Phone + Field_Delim_Len)
#define Phone_Enable_Start(i)    ((i) * Phone_Record_Size + Max_Valid_Phone + Max_Valid_Password + (2 * Field_Delim_Len))


#define second_Password_Len	15
#define alarm_bat_en_Len 	1
#define device_phone_Len 	12
#define android_ver_Len 	8
#define imei_Len 			16
#define ip_Len 				32
#define port_Len 			10

#define second_password_start_Index	Phone_NUMBER_Start(MAX_AUTHORIZED_PHONES)	// Second_Pass
#define alarm_bat_en_start_Index	second_password_start_Index + second_Password_Len +	1// AlarmBatEn
#define device_phone_start_Index	alarm_bat_en_start_Index + alarm_bat_en_Len	+ 1// Device_Phone
#define android_ver_start_Index 	device_phone_start_Index + device_phone_Len + 1// Android_Ver
#define imei_start_Index 			android_ver_start_Index + android_ver_Len + 1// IMEI
#define ip_start_Index 				imei_start_Index + imei_Len + 1// IP
#define port_start_Index 			ip_start_Index + ip_Len + 1// PORT




// Status constants for enabling/disabling phone entries
#define Active    1
#define Deactive  0

// Enum for phone status (note: struct currently uses 'char' instead of this enum)
typedef enum {
    PHONE_DISABLED = 0,
    PHONE_ENABLED  = 1
} phone_status_t;

// Structure definition for a single authorized phone entry
typedef struct {
    char Enable;                ///< Enable status: Active (1) or Deactive (0)
    char Number[Number_Phone_Len];            ///< Phone number (max 11 digits + null terminator)
    char Password[Password_Len];          ///< Primary password (max 14 chars + null terminator)
} authorized_phone_t;

typedef struct {
    char Second_Password[second_Password_Len];   // رمز دوم
    char AlarmBatEn;        // فعال/غیرفعال بودن آلارم باتری (0/1)
    char Device_Phone[device_phone_Len];  // شماره دستگاه (اگر متفاوت از تلفن‌های مجاز باشد)
    char Android_Ver[android_ver_Len];    // نسخه اندروید (رشته عددی)
    char IMEI[imei_Len];          // IMEI دستگاه (15 رقم + null)
    char IP[ip_Len];            // آدرس سرور
    char PORT[port_Len];               // پورت سرور
} device_config_t;



extern authorized_phone_t Phone[MAX_AUTHORIZED_PHONES];
extern device_config_t DeviceConfig;

void main_load_config(char* PERSISTENT_FILE);

// Function declaration for loading configuration from UFS
void device_load_config(void);

// Define function pointer type for config updaters
typedef bool (*config_setter_func_t)(char* config_buffer, void* user_data);
bool update_primary_password_fixed(char* config_string, void* user_data);
bool update_phone_number_fixed(char* config_string, void* user_data);
bool update_phone_enable_fixed(char* config_string, void* user_data);
bool update_second_pass(char* config_string, void* user_data);
bool update_alarm_bat_en(char* config_string, void* user_data);
bool update_device_phone(char* config_string, void* user_data);
bool update_android_ver(char* config_string, void* user_data);
bool update_imei(char* config_string, void* user_data);
bool update_ip(char* config_string, void* user_data);
bool update_port(char* config_string, void* user_data);
void save_selected_config(char* PERSISTENT_FILE, config_setter_func_t setter_func, void* user_data);
void save_main_config(char* PERSISTENT_FILE);
#endif // DEVICE_CONFIG_H
