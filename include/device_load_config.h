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

// Minimum and maximum valid lengths for phone number (exclusive bounds)
#define Len_Number_Phone	10
#define Min_Valid_Phone 	8
#define Max_Valid_Phone		12

// Minimum and maximum valid lengths for password (Min inclusive, Max exclusive)
#define Len_Password		10
#define Min_Valid_Password  4
#define Max_Valid_Password  15


#define second_password_start_Index	285	// Second_Pass
#define alarm_bat_en_start_Index	306	// AlarmBatEn
#define device_phone_start_Index	321	// Device_Phone
#define android_ver_start_Index 	344	// Android_Ver
#define imei_start_Index 			361 // IMEI
#define ip_start_Index 				381 // IP
#define port_start_Index 			419 // PORT


#define second_Password_Len	14
#define alarm_bat_en_Len 	1
#define device_phone_Len 	11
#define android_ver_Len 	7
#define imei_Len 			15
#define ip_Len 				31
#define port_Len 			10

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
    char Number[12];            ///< Phone number (max 11 digits + null terminator)
    char Password[15];          ///< Primary password (max 14 chars + null terminator)

    // Metadata for UFS string manipulation (fixed per index)
    const u32 Number_Start_Index;
    const u32 Password_Start_Index;
    const u32 Enable_Start_Index;
} authorized_phone_t;

typedef struct {
    char Second_Password[15];   // رمز دوم
    char AlarmBatEn;        // فعال/غیرفعال بودن آلارم باتری (0/1)
    char Device_Phone[12];  // شماره دستگاه (اگر متفاوت از تلفن‌های مجاز باشد)
    char Android_Ver[8];    // نسخه اندروید (رشته عددی)
    char IMEI[16];          // IMEI دستگاه (15 رقم + null)
    char IP[32];            // آدرس سرور
    char PORT[10];               // پورت سرور
} device_config_t;

// Maximum number of authorized phones supported (array size is 4)
#define MAX_AUTHORIZED_PHONES 4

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
