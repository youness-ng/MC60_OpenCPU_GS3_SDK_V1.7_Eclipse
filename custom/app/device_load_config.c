// =============================================================================
// QUECTEL BASE & STANDARD LIBRARIES
// =============================================================================
#include "ql_type.h"
#include "ql_stdlib.h"
#include "ql_common.h"
#include "ril.h"
#include "ql_fs.h"

// =============================================================================
// CUSTOM DRIVERS
// =============================================================================
#include "sayeh_ufs.h"
#include "sayeh_uart.h"

// =============================================================================
// APPLICATION MODULES
// =============================================================================
#include "device_load_config.h"      // Device configuration structures
#include "main_burglar_alarm.h"      // Global constants and enums
#include "sayeh_text_parser.h"       // Text parsing utilities

// =============================================================================
// GLOBAL VARIABLES
// =============================================================================

// Global array to hold up to 4 authorized phone entries
authorized_phone_t phone[MAX_AUTHORIZED_PHONES] = {
    { DEACTIVE, "9", "1234" },
    { DEACTIVE, "9", " "    },
    { DEACTIVE, "9", " "    },
    { DEACTIVE, "9", " "    }
};

// Global device configuration (singleton)
device_config_t device_config = {
    "12345",                // Secondary password
    1,                      // Battery alarm enable flag
    " ",                    // Device phone number
    "0",                    // Android version string
    "869531071911444",      // IMEI (15 digits)
    "www.sayehgps.ir",      // Server IP address
    "13421"                 // Server port (as string)
};

// Buffers for secondary password (ASCII and UTF-16 hex)
char second_password[SECOND_PASSWORD_LEN] = {0};
char second_password_unicode[SECOND_PASSWORD_LEN * 4] = {0};

// =============================================================================
// STATIC LOADER FUNCTIONS
// =============================================================================

/**
 * @brief Load owner phone (Phone[0]) configuration from raw buffer.
 */
static void load_owner_phones(char* data_read) {
	phone[0].enable = DEACTIVE;
    Ql_strcpy(phone[0].number, "9");
    Ql_strcpy(phone[0].password, "1234");

    if (data_read == NULL) return;

    Ql_memset(second_password, 0, sizeof(second_password));
    Ql_memset(second_password_unicode, 0, sizeof(second_password_unicode));

    // Extract phone number
    Sy_strlcpy(phone[0].number, data_read + PHONE_NUMBER_START(0), PHONE_NUMBER_LEN);

    u32 len_number = Ql_strlen(phone[0].number);
    if (len_number > MIN_VALID_PHONE && len_number < MAX_VALID_PHONE) {
    	phone[0].enable = ACTIVE;

        // Extract primary password
        Sy_strlcpy(phone[0].password, data_read + PHONE_PASSWORD_START(0), PHONE_PASSWORD_LEN);

        u32 len_pass = Ql_strlen(phone[0].password);
        if (len_pass <= MIN_VALID_PASSWORD || len_pass >= MAX_VALID_PASSWORD) {
            Ql_strcpy(phone[0].password, "1234");
        }

        // Extract secondary password
        Sy_strlcpy(second_password, data_read + SECOND_PASSWORD_START, SECOND_PASSWORD_LEN);

        u32 len_sec = Ql_strlen(second_password);
        if (len_sec > MIN_VALID_PASSWORD && len_sec < MAX_VALID_PASSWORD) {
            if (!utf8_to_utf16_hex(second_password_unicode, second_password, sizeof(second_password_unicode))) {
                second_password[0] = '\0';
                second_password_unicode[0] = '\0';
            }
        } else {
            second_password[0] = '\0';
            second_password_unicode[0] = '\0';
        }
    }

    APP_DEBUG("\r\n Phone[0].Number: %s\r\n", phone[0].number);
    APP_DEBUG("\r\n Phone[0].Password: %s\r\n", phone[0].password);
    APP_DEBUG("\r\n Second_Password: %s\r\n", second_password);
    APP_DEBUG("\r\n Second_Password_unicode: %s\r\n", second_password_unicode);
}

/**
 * @brief Load a single user phone (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 */
static void load_user_phones(char* data_read, u8 phone_index) {
	phone[phone_index].enable = DEACTIVE;
    Ql_strcpy(phone[phone_index].number, "9");
    Ql_strcpy(phone[phone_index].password, "0");

    if (data_read == NULL) return;

    Sy_strlcpy(phone[phone_index].number, data_read + PHONE_NUMBER_START(phone_index), PHONE_NUMBER_LEN);

    u32 len_number = Ql_strlen(phone[phone_index].number);
    if (len_number > MIN_VALID_PHONE && len_number < MAX_VALID_PHONE) {
        char en_char = data_read[PHONE_ENABLE_START(phone_index)];
        phone[phone_index].enable = (en_char == '1') ? ACTIVE : DEACTIVE;

        Sy_strlcpy(phone[phone_index].password, data_read + PHONE_PASSWORD_START(phone_index), PHONE_PASSWORD_LEN);

        u32 len_pass = Ql_strlen(phone[phone_index].password);
        if (len_pass <= MIN_VALID_PASSWORD || len_pass >= MAX_VALID_PASSWORD) {
            Ql_strcpy(phone[phone_index].password, "0");
        }
    }

    APP_DEBUG("\r\n Phone[%d].Number: %s\r\n", phone_index, phone[phone_index].number);
    APP_DEBUG("\r\n Phone[%d].Enable: %u\r\n", phone_index, phone[phone_index].enable);
    APP_DEBUG("\r\n Phone[%d].Password: %s\r\n", phone_index, phone[phone_index].password);
}

/**
 * @brief Load all user phones (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 */
static void load_users_phones(char* data_read) {
    for (u8 i = 1; i < MAX_AUTHORIZED_PHONES; i++) {
        load_user_phones(data_read, i);
    }
}

/**
 * @brief Load global device configuration from raw buffer.
 */
static void load_global_config(char* data_read) {
    if (data_read == NULL) return;

    char alarm_char = data_read[ALARM_BAT_EN_START];
    device_config.alarm_bat_en = (alarm_char == '1') ? 1 : 0;

    Sy_strlcpy(device_config.device_phone, data_read + DEVICE_PHONE_START, DEVICE_PHONE_LEN);
    u32 len_phone = Ql_strlen(device_config.device_phone);
    if (len_phone <= MIN_VALID_PHONE || len_phone >= MAX_VALID_PHONE) {
        device_config.device_phone[0] = '\0';
    }

    Sy_strlcpy(device_config.android_ver, data_read + ANDROID_VER_START, ANDROID_VER_LEN);
    Sy_strlcpy(device_config.imei, data_read + IMEI_START, IMEI_LEN);

    Sy_strlcpy(device_config.ip, data_read + IP_START, IP_LEN);
    if (Ql_strlen(device_config.ip) == 0) {
        Sy_strlcpy(device_config.ip, "www.sayehgps.ir", IP_LEN);
    }

    Sy_strlcpy(device_config.port, data_read + PORT_START, PORT_LEN);
    if (Ql_strlen(device_config.port) == 0) {
        Ql_strcpy(device_config.port, "13421");
    }

    APP_DEBUG("\r\n AlarmBatEn: %u\r\n", device_config.alarm_bat_en);
    APP_DEBUG("\r\n Device_Phone: %s\r\n", device_config.device_phone);
    APP_DEBUG("\r\n Android_Ver: %s\r\n", device_config.android_ver);
    APP_DEBUG("\r\n IMEI: %s\r\n", device_config.imei);
    APP_DEBUG("\r\n IP: %s\r\n", device_config.ip);
    APP_DEBUG("\r\n PORT: %s\r\n", device_config.port);
}

// =============================================================================
// PUBLIC FUNCTIONS
// =============================================================================

/**
 * @brief Main configuration loader from UFS file.
 */
void main_load_config(char* persistent_file) {
	char buffer_temp[MAIN_CONFIG_END];

//    Ql_memset(buffer_temp, 0, sizeof(buffer_temp));
    load_array_from_ufs(persistent_file, buffer_temp, MAIN_CONFIG_END);
    APP_DEBUG("\r\n Memory: %s\r\n", buffer_temp);

    load_owner_phones(buffer_temp);
    load_users_phones(buffer_temp);
    load_global_config(buffer_temp);
}

/**
 * @brief Load device configuration using default file path.
 */
void device_load_config(void) {
    main_load_config(MAIN_CONFIG_FILE);
}

// =============================================================================
// CONFIGURATION UPDATE HELPERS
// =============================================================================

/**
 * @brief Update a fixed-width string field in the config buffer.
 */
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

/**
 * @brief Update a single-character field in the config buffer.
 */
bool update_char_field(char* config_buffer, u32 start_index, char value_char) {
    if (!config_buffer) return false;
    config_buffer[start_index] = value_char;
    return true;
}

// =============================================================================
// FIELD-SPECIFIC UPDATERS
// =============================================================================

bool update_phone_number_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    return update_string_field_fixed(
        config_string,
        phone[phone_index].number,
        PHONE_NUMBER_START(phone_index),
        MIN_VALID_PHONE,
        MAX_VALID_PHONE
    );
}

bool update_primary_password_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    return update_string_field_fixed(
        config_string,
        phone[phone_index].password,
        PHONE_PASSWORD_START(phone_index),
        MIN_VALID_PASSWORD,
        MAX_VALID_PASSWORD
    );
}

bool update_phone_enable_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    char en_char = phone[phone_index].enable ? '1' : '0';
    return update_char_field(config_string, PHONE_ENABLE_START(phone_index), en_char);
}

bool update_second_pass(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.second_password,
        SECOND_PASSWORD_START,
        MIN_VALID_PASSWORD,
        MAX_VALID_PASSWORD
    );
}

bool update_alarm_bat_en(char* config_string, void* user_data) {
    char en_char = device_config.alarm_bat_en ? '1' : '0';
    return update_char_field(config_string, ALARM_BAT_EN_START, en_char);
}

bool update_device_phone(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.device_phone,
        DEVICE_PHONE_START,
        MIN_VALID_PHONE,
        MAX_VALID_PHONE
    );
}

bool update_android_ver(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.android_ver,
        ANDROID_VER_START,
        MIN_VALID_ANDROID,
        MAX_VALID_ANDROID
    );
}

bool update_imei(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.imei,
        IMEI_START,
        MIN_VALID_IMEI,
        MAX_VALID_IMEI
    );
}

bool update_ip(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.ip,
        IP_START,
        MIN_VALID_IP,
        MAX_VALID_IP
    );
}

bool update_port(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.port,
        PORT_START,
        1, 10
    );
}

// =============================================================================
// BULK UPDATERS
// =============================================================================

/**
 * @brief Apply a config updater function to all authorized phone entries.
 *
 * @param config_buffer Pointer to the raw configuration buffer (UFS format)
 * @param updater       Function pointer (e.g., update_phone_number_fixed)
 * @return true if all updates succeeded, false if any failed
 */
static bool update_all_phones(char* config_buffer, config_setter_func_t updater) {
    if (!config_buffer || !updater) return false;

    bool all_success = true;
    for (u8 i = 0; i < MAX_AUTHORIZED_PHONES; i++) {
        if (!updater(config_buffer, &i)) {
            all_success = false;
        }
    }
    return all_success;
}

bool update_all_phone_numbers(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_phone_number_fixed);
}

bool update_all_phone_passwords(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_primary_password_fixed);
}

bool update_all_phone_enables(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_phone_enable_fixed);
}

// =============================================================================
// CONFIGURATION FILE I/O
// =============================================================================

bool load_config_from_ufs(const char* persistent_file, char* config_buffer, u32 buffer_size) {
    if (!persistent_file || !config_buffer || buffer_size == 0) return false;
    Ql_memset(config_buffer, 0, buffer_size);
    if (!load_array_from_ufs(persistent_file, config_buffer, buffer_size)) {
        APP_DEBUG("Failed to load config from UFS\r\n");
        return false;
    }
    APP_DEBUG("\r\n Loaded: %s\r\n", config_buffer);
    return true;
}

static void save_config_internal(
    char* config_buffer,
    u32 buffer_size,
    const char* persistent_file,
    config_setter_func_t setter_func,
    void* user_data,
    bool load_from_file
) {
    if (!config_buffer || !persistent_file || !setter_func) return;

    if (load_from_file) {
        if (!load_config_from_ufs(persistent_file, config_buffer, buffer_size)) {
            return;
        }
    }

    if (setter_func(config_buffer, user_data)) {
        if (save_array_to_ufs(persistent_file, config_buffer, buffer_size)) {
            // APP_DEBUG("Config saved successfully!\r\n");
        } else {
            APP_DEBUG("Failed to save config to UFS!\r\n");
        }
    } else {
        APP_DEBUG("Setter function rejected update.\r\n");
    }
}

void save_selected_config_from_string(char* buffer, const char* persistent_file, config_setter_func_t setter_func, void* user_data) {
    save_config_internal(buffer, MAIN_CONFIG_END, persistent_file, setter_func, user_data, false);
}

void save_selected_config_from_file(const char* persistent_file, config_setter_func_t setter_func, void* user_data) {
	char buffer_temp[MAIN_CONFIG_END];
    save_config_internal(buffer_temp, MAIN_CONFIG_END, persistent_file, setter_func, user_data, true);
}

void save_main_config(char* persistent_file) {
	char buffer_temp[MAIN_CONFIG_END];

    if (!load_config_from_ufs(persistent_file, buffer_temp, MAIN_CONFIG_END)) {
        return;
    }

    save_selected_config_from_string(buffer_temp, persistent_file, update_all_phone_numbers, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_all_phone_passwords, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_all_phone_enables, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_second_pass, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_alarm_bat_en, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_device_phone, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_android_ver, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_imei, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_ip, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, update_port, NULL);

    APP_DEBUG("\r\n Buffer = %s\r\n", buffer_temp);
}
