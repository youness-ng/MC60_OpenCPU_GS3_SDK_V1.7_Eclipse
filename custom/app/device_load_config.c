#include "device_load_config.h"
#include "main_burglar_alarm.h"
#include "sayeh_text_parser.h"
#include "ql_stdlib.h"
#include "ql_common.h"
#include "ril.h"
#include "sayeh_ufs.h"
#include "sayeh_uart.h"
#include "ql_fs.h"

// Global array to hold up to 4 authorized phone entries (only index 0 is used in current logic)
authorized_phone_t Phone[MAX_AUTHORIZED_PHONES] = {
    { Deactive, "9", "1234",	14,42,65},  	// Phone[0]
    { Deactive, "9", " ",		82,110,134},  	// Phone[1]
    { Deactive, "9", " ",      	150,178,202},	// Phone[2]
    { Deactive, "9", " ",     	218,246,270}	// Phone[3]
};

device_config_t DeviceConfig = {
    "12345",    // Second_Pass
    1,          // AlarmBatEn
    " ",        // Device_Phone
    "0",        // Android_Ver
    "869531071911444", // IMEI
    "www.sayehgps.ir", // IP
    13421,      // PORT
};

// Buffer for secondary password in ASCII format (max 14 chars + null terminator)
char Second_Password[15] = {0};

// Buffer reserved for potential Unicode representation of secondary password (15 chars * 4 bytes per UTF-8 char)
char Second_Password_unicode[15*4] = {0};




// Static function to parse and load authorized phone configuration from raw string data
static void load_owner_phones(char* Data_Read_) {
    Phone[0].Enable = Deactive;
    Ql_strcpy(Phone[0].Number, "9");
    Ql_strcpy(Phone[0].Password, "1234");

    if (Data_Read_ == NULL) return;

    Ql_memset(Second_Password, 0, sizeof(Second_Password));
    Ql_memset(Second_Password_unicode, 0, sizeof(Second_Password_unicode));

    // Extract phone number
    Sy_strlcpy(Phone[0].Number, Data_Read_ + Phone[0].Number_Start_Index, Len_Number_Phone);
    Phone[0].Number[10] = '\0';

    u32 len_Number = Ql_strlen(Phone[0].Number);
    if (len_Number > Min_Valid_Phone && len_Number < Max_Valid_Phone) {
        Phone[0].Enable = Active;

        // Extract primary password
        Sy_strlcpy(Phone[0].Password, Data_Read_ + Phone[0].Password_Start_Index, Len_Password);
        Phone[0].Password[sizeof(Phone[0].Password) - 1] = '\0';

        u32 len_pass = Ql_strlen(Phone[0].Password);
        if (len_pass <= Min_Valid_Password || len_pass >= Max_Valid_Password) {
            Ql_strcpy(Phone[0].Password, "1234");
        }

        // Extract secondary password
        Sy_strlcpy(Second_Password, Data_Read_ + second_password_start_Index, second_Password_Len);
        Second_Password[10] = '\0';

        u32 len_sec = Ql_strlen(Second_Password);
        if (len_sec > Min_Valid_Password && len_sec < Max_Valid_Password) {
            // ✅ Convert Second_Pass (UTF-8) to Unicode hex string in Second_Pass_unicode
            if (!utf8_to_utf16_hex(Second_Password_unicode, Second_Password, sizeof(Second_Password_unicode))) {
                // Conversion failed → clear both
                Second_Password[0] = '\0';
                Second_Password_unicode[0] = '\0';
            }
        } else {
            Second_Password[0] = '\0';
            Second_Password_unicode[0] = '\0';
        }
    }

    APP_DEBUG("\r\n Phone[0].Number: %s\r\n", Phone[0].Number);
    APP_DEBUG("\r\n Phone[0].Password: %s\r\n", Phone[0].Password);
    APP_DEBUG("\r\n Second_Password: %s\r\n", Second_Password);
    APP_DEBUG("\r\n Second_Password_unicode: %s\r\n", Second_Password_unicode);
}


static void load_user_phones(char* Data_Read_, u8 Phone_Index) {
    // Initialize with default disabled state
    Phone[Phone_Index].Enable = Deactive;

    // Set default phone number and primary password
    Ql_strcpy(Phone[Phone_Index].Number, "9");
    Ql_strcpy(Phone[Phone_Index].Password, "0");

    if (Data_Read_ == NULL) return;

    // Clear secondary password buffers (even if not used, keep as in original)
    Ql_memset(Second_Password, 0, sizeof(Second_Password));

    // Extract phone number from offset 82 (max 10 chars)
    Sy_strlcpy(Phone[Phone_Index].Number, Data_Read_ + Phone[Phone_Index].Number_Start_Index, Len_Number_Phone);
    Phone[Phone_Index].Number[10] = '\0'; // Ensure null termination

    u32 len_Number = Ql_strlen(Phone[Phone_Index].Number);
    if (len_Number > Min_Valid_Phone && len_Number < Max_Valid_Phone) {

        // Extract Enable flag (from offset 92, 1 char)
        // Note: original code had bug — Enable is not a string!
        // We assume it's a single char: '1' = Active, otherwise Deactive
        Phone[Phone_Index].Enable = ((Data_Read_ + Phone[Phone_Index].Enable_Start_Index) == '0') ? Deactive : Active;

        // --- Replace extract_param_comma with fixed offset ---
        // Assume password starts at offset 93 (right after Enable char)
        Sy_strlcpy(Phone[Phone_Index].Password, Data_Read_ + Phone[Phone_Index].Password_Start_Index, Len_Password);
        Phone[Phone_Index].Password[10] = '\0';

        // Validate primary password length
        u32 len_pass = Ql_strlen(Phone[Phone_Index].Password);
        if (len_pass <= Min_Valid_Password|| len_pass >= Max_Valid_Password) {
            Ql_strcpy(Phone[Phone_Index].Password, "0"); // Reset to default if invalid
        }
    }

    // Debug output (fixed index)
    APP_DEBUG("\r\n Phone[%d].Number: %s\r\n", Phone_Index, Phone[Phone_Index].Number);
    APP_DEBUG("\r\n Phone[%d].Enable: %u\r\n", Phone_Index, Phone[Phone_Index].Enable);
    APP_DEBUG("\r\n Phone[%d].Password: %s\r\n", Phone_Index, Phone[Phone_Index].Password);
    APP_DEBUG("\r\n Second_Pass: %s\r\n", Second_Password);
}

static void load_users_phones(char* Data_Read_){
	for(u8 i = 1; i < 4; i++) load_user_phones(Buffer_Temp,i);
}

static void load_global_config(char* Data_Read_) {
    if (Data_Read_ == NULL) return;

    // --- AlarmBatEn (1 byte: '0' or '1') ---
    char alarm_char = Data_Read_[alarm_bat_en_start_Index];
    DeviceConfig.AlarmBatEn = (alarm_char == '1') ? 1 : 0;

    // --- Device_Phone ---
    Sy_strlcpy(DeviceConfig.Device_Phone, Data_Read_ + device_phone_start_Index, device_phone_Len);
    DeviceConfig.Device_Phone[device_phone_Len] = '\0';

    u32 len_phone = Ql_strlen(DeviceConfig.Device_Phone);
    if (len_phone <= Min_Valid_Phone || len_phone >= Max_Valid_Phone) {
        DeviceConfig.Device_Phone[0] = '\0'; // یا مقدار پیش‌فرض دلخواه
    }

    // --- Android_Ver ---
    Sy_strlcpy(DeviceConfig.Android_Ver, Data_Read_ + android_ver_start_Index, android_ver_Len);
    DeviceConfig.Android_Ver[android_ver_Len] = '\0';

    // --- IMEI (15 رقم) ---
    Sy_strlcpy(DeviceConfig.IMEI, Data_Read_ + imei_start_Index, imei_Len);
    DeviceConfig.IMEI[imei_Len] = '\0';

//    // Optional: validate IMEI length (standard is 15 digits)
//    if (Ql_strlen(DeviceConfig.IMEI) != 15) {
//        Sy_strlcpy(DeviceConfig.IMEI, "000000000000000", imei_Len);
//    }

    // --- IP ---
    Sy_strlcpy(DeviceConfig.IP, Data_Read_ + ip_start_Index, ip_Len);
    DeviceConfig.IP[ip_Len] = '\0';

    if(Ql_strlen(DeviceConfig.IP) == 0){
    	Sy_strlcpy(DeviceConfig.IP,"www.sayehgps.ir", ip_Len);
    }

    // --- PORT ---
    Sy_strlcpy(DeviceConfig.PORT, Data_Read_ + port_start_Index, port_Len);
    DeviceConfig.PORT[port_Len-1] = '\0';

    // Optional: set default if empty
    if (Ql_strlen(DeviceConfig.PORT) == 0) {
        Ql_strcpy(DeviceConfig.PORT, "13421");
    }

    // Debug output (fixed index)
    APP_DEBUG("\r\n Second_Password: %s\r\n", DeviceConfig.Second_Password);
    APP_DEBUG("\r\n AlarmBatEn: %u\r\n", DeviceConfig.AlarmBatEn);
    APP_DEBUG("\r\n Device_Phone: %s\r\n", DeviceConfig.Device_Phone);
    APP_DEBUG("\r\n Android_Ver: %s\r\n", DeviceConfig.Android_Ver);
    APP_DEBUG("\r\n IMEI: %s\r\n", DeviceConfig.IMEI);
    APP_DEBUG("\r\n IP: %s\r\n", DeviceConfig.IP);
    APP_DEBUG("\r\n PORT: %s\r\n", DeviceConfig.PORT);
}



void main_load_config(char* PERSISTENT_FILE) {
    // Clear the temporary buffer before reading from UFS
    Ql_memset(Buffer_Temp, 0, sizeof(Buffer_Temp));

    // Load saved configuration data from UFS file into Buffer_Temp
    load_array_from_ufs(PERSISTENT_FILE, Buffer_Temp, sizeof(Buffer_Temp));

    // Debug output: print raw data read from UFS
    APP_DEBUG("\r\n Memory: %s\r\n", Buffer_Temp);

    // Parse the loaded data and initialize phone configuration
    load_owner_phones(Buffer_Temp);

    load_users_phones(Buffer_Temp);

    load_global_config(Buffer_Temp);
}



// Main function to load device configuration from UFS storage
void device_load_config(void) {
	main_load_config(MAIN_CONFING_FILE);
}



// -----------------------------------------------------------------------------
// تابع کمکی: به‌روزرسانی یک فیلد رشته‌ای با عرض ثابت
// -----------------------------------------------------------------------------
bool update_string_field_fixed(
    char* config_buffer,
    const char* value,
    u32 start_index,
    u32 min_width,
    u32 max_width
) {
    if (!config_buffer || !value) return false;

    u32 len = Ql_strlen(value);
    if (len < min_width || len > max_width) {
        return false;
    }

    Ql_memcpy(&config_buffer[start_index], value, len);
    Ql_memset(&config_buffer[start_index + len], ' ', max_width - len);
    return true;
}

// -----------------------------------------------------------------------------
// تابع کمکی: به‌روزرسانی یک فیلد تک‌کاراکتری
// -----------------------------------------------------------------------------
bool update_char_field(char* config_buffer, u32 start_index, char value_char) {
    if (!config_buffer) return false;
    config_buffer[start_index] = value_char;
    return true;
}

// =============================================================================
// توابع خاص — هر کدام فقط پارامترهای مربوطه را به توابع کمکی می‌دهند
// =============================================================================

bool update_primary_password_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    return update_string_field_fixed(
        config_string,
        Phone[phone_index].Password,
        Phone[phone_index].Password_Start_Index,
        4, 10 // Min_Valid_Pass, Max_Valid_Pass - 1
    );
}

bool update_phone_number_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    return update_string_field_fixed(
        config_string,
        Phone[phone_index].Number,
        Phone[phone_index].Number_Start_Index,
        8, 12 // Min_Valid_Phone, Max_Valid_Phone
    );
}

bool update_phone_enable_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    char en_char = Phone[phone_index].Enable ? '1' : '0';
    return update_char_field(config_string, Phone[phone_index].Enable_Start_Index, en_char);
}

bool update_second_pass(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        DeviceConfig.Second_Password,
        second_password_start_Index,
        3, 10
    );
}

bool update_alarm_bat_en(char* config_string, void* user_data) {
    char en_char = DeviceConfig.AlarmBatEn ? '1' : '0';
    return update_char_field(config_string, alarm_bat_en_start_Index, en_char);
}

bool update_device_phone(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        DeviceConfig.Device_Phone,
        device_phone_start_Index,
        3, 10
    );
}

bool update_android_ver(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        DeviceConfig.Android_Ver,
        android_ver_start_Index,
        1, 10
    );
}

bool update_imei(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        DeviceConfig.IMEI,
        imei_start_Index,
        1, 15
    );
}

bool update_ip(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        DeviceConfig.IP,
        ip_start_Index,
        1, 30
    );
}

bool update_port(char* config_string, void* user_data) {
    // فرض: PORT به صورت رشته ذخیره شده (مثلاً "13421")
    return update_string_field_fixed(
        config_string,
        DeviceConfig.PORT,
        port_start_Index,
        1, 10
        );
}

/**
 * @brief Update a specific field in the config file and save it back.
 *
 * This function:
 * 1. Loads the current config from UFS into Buffer_Temp
 * 2. Calls the provided setter function to update a field in Buffer_Temp
 * 3. If the setter returns true, saves Buffer_Temp back to UFS
 *
 * @param PERSISTENT_FILE Path to config file (e.g., "config.txt")
 * @param var             New value for the field (e.g., "98765")
 * @param setter_func     Function that updates a field in the config buffer
 */
void save_selected_config(char* PERSISTENT_FILE, config_setter_func_t setter_func, void* user_data) {
    // Load current config
    Ql_memset(Buffer_Temp, 0, sizeof(Buffer_Temp));
    load_array_from_ufs(PERSISTENT_FILE, Buffer_Temp, sizeof(Buffer_Temp));
    APP_DEBUG("\r\n Memory: %s\r\n", Buffer_Temp);

    // Try to update the field
    if (setter_func != NULL) {
        if (setter_func(Buffer_Temp, user_data)) {
            // Save updated buffer back to UFS
            if (save_array_to_ufs(PERSISTENT_FILE, Buffer_Temp, Ql_strlen(Buffer_Temp))) {
                APP_DEBUG("Config saved successfully!\r\n");
            } else {
                APP_DEBUG("Failed to save config!\r\n");
            }
        } else {
            APP_DEBUG("Setter function reported Number update needed.\r\n");
        }
    }
}

void save_main_config(char* PERSISTENT_FILE) {
    Ql_memset(Buffer_Temp, 0, sizeof(Buffer_Temp));
    load_array_from_ufs(PERSISTENT_FILE, Buffer_Temp, sizeof(Buffer_Temp));
    APP_DEBUG("\r\n Memory: %s\r\n", Buffer_Temp);


	update_primary_password_fixed(Buffer_Temp, &(u8){0});
	update_phone_number_fixed(Buffer_Temp, &(u8){1});
	update_phone_enable_fixed(Buffer_Temp, &(u8){1});
	update_second_pass(Buffer_Temp, &(u8){0});
	update_alarm_bat_en(Buffer_Temp, &(u8){0});
	update_device_phone(Buffer_Temp, &(u8){0});
	update_android_ver(Buffer_Temp, &(u8){0});
	update_imei(Buffer_Temp, &(u8){0});
	update_ip(Buffer_Temp, &(u8){0});
	update_port(Buffer_Temp, &(u8){0});
}

//void Save_device_config(void) {
//	main_save_config(MAIN_CONFING_FILE);
//}
