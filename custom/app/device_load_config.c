// =============================================================================
// QUECTEL BASE & STANDARD LIBRARIES
// =============================================================================
#include "ql_type.h"
#include "ql_stdlib.h"
#include "ql_common.h"
#include "ril.h"
#include "ql_fs.h"
#include "ql_error.h"
#include "ril_system.h"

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


ZoneInfo zones[ZONE_COUNT];

// Static zone configuration array (non-const to allow runtime name updates)
ZoneInfo zones[] = {
    {
        PINNAME_PCM_CLK,
        "خانه",
        ZONE_MODE_SECURITY,          // Fixed: was 'zoneType' → 'zone_mode'
        ZONE_NORMALLY_CLOSED,     // Fixed: was 'normalState' → 'normal_state'
        ZONE_ALLOW_IN_SEMI_ACTIVE  // Fixed: was 'semiActivePolicy' → 'semi_active_policy'
    },
    {
        PINNAME_PCM_OUT,
        "انبار",
        ZONE_MODE_CHIME,
        ZONE_NORMALLY_OPEN,
        ZONE_BLOCK_IN_SEMI_ACTIVE
    }
};

// =============================================================================
// STATIC LOADER FUNCTIONS
// =============================================================================

/**
 * @brief Load owner phone (Phone[0]) configuration from raw buffer.
 */
static void load_owner_phones(const char* data_read) {

	phone[0].enable = DEACTIVE;

	APP_DEBUG_TRACE;
    if (data_read == NULL) return;

    Ql_memset(second_password, 0, sizeof(second_password));
    Ql_memset(second_password_unicode, 0, sizeof(second_password_unicode));

    // Extract phone number
    parse_fixed_field(phone[0].number, data_read, PHONE_NUMBER_START(0), PHONE_NUMBER_LEN);

    u32 len_number = Ql_strlen(phone[0].number);
    if (len_number > MIN_VALID_PHONE && len_number < MAX_VALID_PHONE) {
    	phone[0].enable = ACTIVE;

        // Extract primary password
    	parse_fixed_field(phone[0].password, data_read, PHONE_PASSWORD_START(0), PHONE_PASSWORD_LEN);

        u32 len_pass = Ql_strlen(phone[0].password);
        if (len_pass <= MIN_VALID_PASSWORD || len_pass >= MAX_VALID_PASSWORD) {
            Ql_strcpy(phone[0].password, "1234");
        }

        // Extract secondary password
        parse_fixed_field(second_password, data_read, SECOND_PASSWORD_START, SECOND_PASSWORD_LEN);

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
    else{
    	Ql_strcpy(phone[0].number, "9");
    	Ql_strcpy(phone[0].password, "1234");
        second_password[0] = '\0';
        second_password_unicode[0] = '\0';
    }

    APP_DEBUG("Phone[0].Number: %s\r\n", phone[0].number);
    APP_DEBUG("Phone[0].Password: %s\r\n", phone[0].password);
    APP_DEBUG("Second_Password: %s\r\n", second_password);
    APP_DEBUG("Second_Password_unicode: %s\r\n", second_password_unicode);
}

/**
 * @brief Load a single user phone (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 */
static void load_user_phones(const char* data_read, u8 phone_index) {
	phone[phone_index].enable = DEACTIVE;

    APP_DEBUG_TRACE;
    if (data_read == NULL) return;

    parse_fixed_field(phone[phone_index].number, data_read, PHONE_NUMBER_START(phone_index), PHONE_NUMBER_LEN);

    u32 len_number = Ql_strlen(phone[phone_index].number);
    if (len_number > MIN_VALID_PHONE && len_number < MAX_VALID_PHONE) {
        char en_char = data_read[PHONE_ENABLE_START(phone_index)];
        phone[phone_index].enable = (en_char == '1') ? ACTIVE : DEACTIVE;

        parse_fixed_field(phone[phone_index].password, data_read, PHONE_PASSWORD_START(phone_index), PHONE_PASSWORD_LEN);

        u32 len_pass = Ql_strlen(phone[phone_index].password);
        if (len_pass <= MIN_VALID_PASSWORD || len_pass >= MAX_VALID_PASSWORD) {
            phone[phone_index].password[0] = '\0';
        }
    }
    else{
		Ql_strcpy(phone[phone_index].number, "9");
		phone[phone_index].password[0] = '\0';
    }

    APP_DEBUG("Phone[%d].Number: %s\r\n", phone_index, phone[phone_index].number);
    APP_DEBUG("Phone[%d].Enable: %u\r\n", phone_index, phone[phone_index].enable);
    APP_DEBUG("Phone[%d].Password: %s\r\n", phone_index, phone[phone_index].password);
}

/**
 * @brief Load all user phones (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 */
static void load_users_phones(const char* data_read) {
    for (u8 i = 1; i < MAX_AUTHORIZED_PHONES; i++) {
        load_user_phones(data_read, i);
    }
}

/**
 * @brief Load global device configuration from raw buffer.
 */
static void load_global_config(const char* data_read) {
	APP_DEBUG_TRACE;
    if (data_read == NULL) return;

    char alarm_char = data_read[ALARM_BAT_EN_START];
    device_config.alarm_bat_en = (alarm_char == '1') ? 1 : 0;

    parse_fixed_field(device_config.device_phone, data_read, DEVICE_PHONE_START, DEVICE_PHONE_LEN);

    u32 len_phone = Ql_strlen(device_config.device_phone);
    if (len_phone <= MIN_VALID_PHONE || len_phone >= MAX_VALID_PHONE) {
        device_config.device_phone[0] = '\0';
    }

    parse_fixed_field(device_config.android_ver, data_read, ANDROID_VER_START, ANDROID_VER_LEN);

    parse_fixed_field(device_config.imei, data_read, IMEI_START, IMEI_LEN);

    u32 len_imei = Ql_strlen(device_config.imei);
    if (len_imei <= MIN_VALID_IMEI || len_imei >= MAX_VALID_IMEI) {
        device_config.imei[0] = '\0';
    }

    parse_fixed_field(device_config.ip, data_read, IP_START, IP_LEN);

    if (Ql_strlen(device_config.ip) == 0) {
        Sy_strlcpy(device_config.ip, "www.sayehgps.ir", IP_LEN);
    }

    parse_fixed_field(device_config.port, data_read, PORT_START, PORT_LEN);

    if (Ql_strlen(device_config.port) == 0) {
        Ql_strcpy(device_config.port, "13421");
    }

    APP_DEBUG("AlarmBatEn: %u\r\n", device_config.alarm_bat_en);
    APP_DEBUG("Device_Phone: %s\r\n", device_config.device_phone);
    APP_DEBUG("Android_Ver: %s\r\n", device_config.android_ver);
    APP_DEBUG("IMEI: %s\r\n", device_config.imei);
    APP_DEBUG("IP: %s\r\n", device_config.ip);
    APP_DEBUG("PORT: %s\r\n", device_config.port);
}

// =============================================================================
// PUBLIC FUNCTIONS
// =============================================================================

/**
 * @brief Load configuration from buffer (or apply defaults if buffer is empty).
 *
 * @param config_buffer Pointer to config string (can be NULL or empty for defaults)
 * @param is_default    true if loading hard-coded defaults (for logging clarity)
 */
static void load_config_from_buffer(const char* config_buffer, bool is_default) {
    if (is_default) {
        APP_DEBUG("\r\n[CONFIG] Applying hard-coded default configuration.\r\n");
    } else {
        APP_DEBUG("\r\n[CONFIG] Parsing configuration from buffer:\r\n[%s]\r\n",
                  config_buffer ? config_buffer : "<NULL>");
    }

    // Reset all config to safe defaults first
    Ql_memset(&phone, 0, sizeof(phone));
    Ql_memset(&device_config, 0, sizeof(device_config));

    // Load sections
    load_owner_phones(config_buffer);
    load_users_phones(config_buffer);
    load_global_config(config_buffer);

    APP_DEBUG("[CONFIG] Loading completed.\r\n");
}

/**
 * @brief Main configuration loader from UFS file.
 */
void main_load_config(char* persistent_file) {
	APP_DEBUG_TRACE;
    APP_DEBUG("\r\n[CONFIG] Loading config from file: %s\r\n", persistent_file);

    char buffer_temp[MAIN_CONFIG_END] = {0};

    s32 ret = Ql_FS_Check(persistent_file);
    if (ret != QL_RET_OK) {
        APP_DEBUG("[CONFIG] File not found. Creating with default values.\r\n");

        // map:
        // Phone[0].Number,Phone[0].Password,phone[0].enable
        // Phone[1].Number,Phone[1].Password,phone[1].enable
        // Phone[2].Number,Phone[2].Password,phone[2].enable
        // Phone[3].Number,Phone[3].Password,phone[3].enable
        // Second_Password,AlarmBatEn,Device_Phone,Android_Ver,IMEI,IP,PORT
        const char* default_cfg =
            "09379315072 ,1234           ,1,"
            "09158052858 ,               ,0,"
            "            ,               ,0,"
            "            ,               ,0,"
            "12345          ,1,            ,0       ,"
            "                ,www.sayehgps.ir                 ,13421     ,";

        if (save_array_to_ufs(persistent_file, default_cfg, Ql_strlen(default_cfg))) {
            APP_DEBUG("[CONFIG] Default config saved to UFS successfully.\r\n");
            load_config_from_buffer(default_cfg, false); // parse the string we just saved
        } else {
            APP_DEBUG("[CONFIG] Failed to save default config to UFS!\r\n");
            load_config_from_buffer(NULL, true); // fallback: hard-coded defaults
        }
    } else {
        APP_DEBUG("[CONFIG] File exists. Loading from UFS...\r\n");
        load_array_from_ufs(persistent_file, buffer_temp, sizeof(buffer_temp));
        load_config_from_buffer(buffer_temp, false);
    }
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

static bool save_config_internal(
    char* config_buffer,
    u32 buffer_size,
    const char* persistent_file,
    config_setter_func_t setter_func,
    void* user_data,
    bool load_from_file
) {
    if (!config_buffer || !persistent_file || !setter_func) return false;

    if (load_from_file) {
        if (!load_config_from_ufs(persistent_file, config_buffer, buffer_size)) {
            return false;
        }
    }

    if (setter_func(config_buffer, user_data)) {
        if (save_array_to_ufs(persistent_file, config_buffer, buffer_size)) {
            APP_DEBUG("Config saved successfully!\r\n");
        } else {
            APP_DEBUG("Failed to save config to UFS!\r\n");
            return false;
        }
    } else {
        APP_DEBUG("Setter function rejected update.\r\n");
        return false;
    }
    return true;
}

bool save_selected_config_from_string(char* buffer, const char* persistent_file, config_setter_func_t setter_func, void* user_data) {
    return save_config_internal(buffer, MAIN_CONFIG_END, persistent_file, setter_func, user_data, false);
}

bool save_selected_config_from_file(const char* persistent_file, config_setter_func_t setter_func, void* user_data) {
	char buffer_temp[MAIN_CONFIG_END];
    return save_config_internal(buffer_temp, MAIN_CONFIG_END, persistent_file, setter_func, user_data, true);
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


//bool get_imei(void){
////	APP_DEBUG_TRACE;
////	s32 imei_len = 0;
//	char imei_buf[IMEI_LEN] = {0};
//
////	APP_DEBUG("IMEI: %s\r\n",device_config.imei);
//
////	if(Ql_strlen(device_config.imei) > MIN_VALID_IMEI && Ql_strlen(device_config.imei) < MAX_VALID_IMEI) return true;
//
//	s32 ret = RIL_GetIMEI(imei_buf);
//	if (ret == RIL_AT_SUCCESS && Ql_strlen(imei_buf)) {
//		Ql_memmove(imei_buf,imei_buf+2,IMEI_LEN-1);
//		imei_buf[IMEI_LEN-1] = '\0';
//
//		Sy_strlcpy(device_config.imei, imei_buf, IMEI_LEN);
//		if(save_selected_config_from_file(MAIN_CONFIG_FILE, update_imei, NULL) == true){
//			APP_DEBUG("IMEI: %s\r\n", imei_buf);
//		}
//		else{
//			APP_DEBUG("Failed to save IMEI\r\n");
//			return false;
//		}
//	} else {
//		APP_DEBUG("Failed to get IMEI (err=%d)\r\n", ret);
//		return false;
//	}
//	return true;
//}


//bool get_imei(void) {
//    char imei_buf[32] = {0}; // بزرگ‌تر برای احتیاط
//
//    s32 ret = RIL_GetIMEI(imei_buf);
//    if (ret != RIL_AT_SUCCESS || Ql_strlen(imei_buf) == 0) {
//        APP_DEBUG("Failed to get IMEI (err=%d)\r\n", ret);
//        return false;
//    }
//
//    APP_DEBUG("Raw IMEI: '%s'\r\n", imei_buf);
//
//    // ✅ پاک کردن پیشوندها (OK, +CGSN:, \r\n, space)
//    char* start = imei_buf;
//    while (*start == '\r' || *start == '\n' || *start == ' ') start++;
//    if (Ql_strncmp(start, "+CGSN: ", 7) == 0) start += 7;
//    if (Ql_strncmp(start, "OK", 2) == 0) start += 2;
//    while (*start == ' ' || *start == '\r' || *start == '\n') start++;
//
//    // ✅ فقط رقم‌ها را بگیر
//    char clean_imei[16] = {0};
//    u32 j = 0;
//    for (u32 i = 0; start[i] && j < 15; i++) {
//        if (start[i] >= '0' && start[i] <= '9') {
//            clean_imei[j++] = start[i];
//        }
//    }
//
//    if (j != 15) {
//        APP_DEBUG("Invalid IMEI length (%u)\r\n", j);
//        return false;
//    }
//
//    // ✅ فقط اگر جدید بود، ذخیره کن
//    if (Ql_strcmp(device_config.imei, clean_imei) != 0) {
//        Ql_strcpy(device_config.imei, clean_imei);
//        if (!save_selected_config_from_file(MAIN_CONFIG_FILE, update_imei, NULL)) {
//            APP_DEBUG("Failed to save IMEI\r\n");
//            return false;
//        }
//    }
//
//    APP_DEBUG("IMEI: %s\r\n", device_config.imei);
//    return true;
//}


/**
 * @brief Retrieves IMEI from modem via RIL and saves it to persistent config if valid.
 *
 * Attempts up to IMEI_MAX_RETRY times to get IMEI. After successful fetch,
 * it sanitizes the raw AT response (e.g., skips "+CGSN:", "OK", whitespace),
 * extracts exactly 15 numeric digits, and saves to device_config.imei only if changed.
 *
 * @note Symbolic constants like RIL_AT_SUCCESS/RIL_AT_FAILED are used as defined in SDK context.
 *       If undefined at compile time, they may resolve as weak symbols or require fallback definitions.
 *
 * @return true  if IMEI retrieved, validated (15 digits), and persisted successfully.
 * @return false if retries exhausted, parsing failed, or UFS save failed.
 */
bool get_imei(void) {
    const u8 IMEI_MAX_RETRY = 2;          ///< Max number of retries for RIL_GetIMEI()
    const u16 IMEI_RETRY_DELAY_MS = 500;  ///< Delay between retries (ms)
    char imei_buf[32] = {0};              ///< Buffer for raw IMEI response (oversized for safety)
    char clean_imei[16] = {0};            ///< Parsed IMEI (15 digits + null terminator)
    s32 ret = RIL_AT_FAILED;              ///< Return code from RIL_GetIMEI(); symbolic (may be undefined in some SDKs)
    u8 retry = 0;                          ///< Retry counter

    APP_DEBUG("Fetching IMEI (max %u retries)...\r\n", IMEI_MAX_RETRY);

    // 🔁 Retry loop: attempt up to IMEI_MAX_RETRY times
    while (retry < IMEI_MAX_RETRY) {
        retry++;

        ret = RIL_GetIMEI(imei_buf);  // ← Fetch raw IMEI via RIL

        // Check for success: RIL_AT_SUCCESS and non-empty response
        if (ret == RIL_AT_SUCCESS && Ql_strlen(imei_buf) > 0) {
            APP_DEBUG("Raw IMEI [%u]: '%s'\r\n", retry, imei_buf);
            break;
        }

        APP_DEBUG("RIL_GetIMEI failed (ret=%d), retry %u/%u...\r\n", ret, retry, IMEI_MAX_RETRY);
        if (retry < IMEI_MAX_RETRY) {
            Ql_Sleep(IMEI_RETRY_DELAY_MS);  // Blocking delay — acceptable in task context
        }
    }

    // ✖ Exit early if IMEI could not be obtained after all retries
    if (ret != RIL_AT_SUCCESS) {
        APP_DEBUG("❌ Failed to get IMEI after %u retries.\r\n", IMEI_MAX_RETRY);
        return false;
    }

    // 🧹 Sanitize raw response: skip leading control chars (\r, \n, space)
    char* start = imei_buf;
    while (*start && (*start == '\r' || *start == '\n' || *start == ' ')) {
        start++;
    }

    // 🧹 Skip common AT prefixes: "+CGSN:" (with/without space) or "OK"
    if (Ql_strncmp(start, "+CGSN:", 6) == 0 || Ql_strncmp(start, "+CGSN: ", 7) == 0) {
        // Advance past colon (if found), otherwise skip fixed 7 chars
        start += Ql_strchr(start, ':') ? (Ql_strchr(start, ':') - start + 1) : 7;
    }
    if (Ql_strncmp(start, "OK", 2) == 0) {
        start += 2;
    }
    // Skip trailing whitespace after prefix
    while (*start && (*start == ' ' || *start == '\r' || *start == '\n')) {
        start++;
    }

    // 🔢 Extract only numeric characters (0–9), up to 15 digits
    u32 j = 0;
    for (u32 i = 0; start[i] && j < 15; i++) {
        if (start[i] >= '0' && start[i] <= '9') {
            clean_imei[j++] = start[i];
        }
    }

    // ✅ Validate strict 15-digit IMEI-15 format
    if (j != 15) {
        APP_DEBUG("❌ Invalid IMEI length (%u digits)\r\n", j);
        return false;
    }

    // 💾 Persist to UFS only if new IMEI differs from current one (wear-leveling friendly)
    if (Ql_strcmp(device_config.imei, clean_imei) != 0) {
        Ql_strcpy(device_config.imei, clean_imei);  // Update in-memory config

        // Save via config layer (uses update_imei setter internally)
        if (!save_selected_config_from_file(MAIN_CONFIG_FILE, update_imei, NULL)) {
            APP_DEBUG("❌ Failed to save IMEI to UFS\r\n");
            return false;
        }
        APP_DEBUG("✅ IMEI updated & saved: %s\r\n", device_config.imei);
    } else {
        APP_DEBUG("ℹ️ IMEI unchanged: %s\r\n", device_config.imei);
    }

    return true;
}



