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

/**
 * @brief Global array holding up to #MAX_AUTHORIZED_PHONES authorized phone entries.
 *
 * Initialized with default (inactive) entries.
 */
authorized_phone_t phone[MAX_AUTHORIZED_PHONES] = {
    { DEACTIVE, "9", "1234" },
    { DEACTIVE, "9", " "    },
    { DEACTIVE, "9", " "    },
    { DEACTIVE, "9", " "    }
};

/**
 * @brief Singleton device configuration structure initialized with default values.
 */
device_config_t device_config = {
    "12345",                // Secondary password
    1,                      // Battery alarm enable flag (1 = enabled)
    " ",                    // Device phone number (empty default)
    "0",                    // Android version string
    "869531071911444",      // IMEI (15 digits)
    "www.sayehgps.ir",      // Server IP address (domain name)
    "13421"                 // Server port (as string)
};

/**
 * @brief Buffer for secondary password in ASCII encoding.
 */
char second_password[SECOND_PASSWORD_LEN] = {0};

/**
 * @brief Buffer for secondary password in UTF-16 hex representation (e.g., "00310032..." for "12").
 */
char second_password_unicode[SECOND_PASSWORD_LEN * 4] = {0};

/**
 * @brief Array of zone information structures.
 *
 * Declared twice — first as incomplete, then defined.
 * (Note: The first declaration is redundant and may trigger a compiler warning.)
 */
//ZoneInfo zones[ZONE_COUNT];

/**
 * @brief Static zone configuration array.
 * Non-const to allow runtime name updates (e.g., via configuration loading).
 */
ZoneInfo zones[ZONE_COUNT] = {
    {
    	PINNAME_PCM_CLK,
        "زون یک",
        ZONE_MODE_SECURITY,          // Zone operating mode: security-triggered
        ZONE_NORMALLY_CLOSED,        // Sensor is normally closed (NC)
        ZONE_ALLOW_IN_SEMI_ACTIVE    // Policy during semi-active mode: allow trigger
    },
    {
    	PINNAME_PCM_OUT,
        "زون دو",
        ZONE_MODE_CHIME,             // Zone operating mode: chime-only
        ZONE_NORMALLY_OPEN,          // Sensor is normally open (NO)
        ZONE_BLOCK_IN_SEMI_ACTIVE    // Policy during semi-active mode: block trigger
    }
};

const Enum_PinName zone_pin_name_default[ZONE_COUNT] = {
		PINNAME_PCM_CLK,
		PINNAME_PCM_OUT
};

/**
 * @brief Global variable holding the current system-wide alarm status.
 *
 * Represents the overall alarm state of the device (e.g., disarmed, armed, triggered).
 * Updated by alarm logic modules and referenced by sensors, notifications, and UI.
 */
AlarmStatus system_alarm_status;

/**
 * @brief Enumeration distinguishing main and zone configuration types.
 */
typedef enum {
    CONFIG_MAIN,   ///< Main device configuration (phones, passwords, server, etc.)
    CONFIG_ZONE    ///< Zone-specific configuration (names, modes, policies)
} ConfigType;


// =============================================================================
// CONFIGURATION UPDATE HELPERS
// =============================================================================

/**
 * @brief Update a fixed-width string field in the config buffer.
 *
 * Copies @p value into @p config_buffer at offset @p start_index,
 * pads remainder with spaces, and validates length bounds.
 *
 * @param[in,out] config_buffer Buffer to update (UFS raw format).
 * @param[in]     value         Source string (must be null-terminated).
 * @param[in]     start_index   Start offset in buffer.
 * @param[in]     min_width     Minimum allowed length of @p value.
 * @param[in]     max_width     Maximum allowed length of @p value.
 * @return true on success; false if validation fails or pointers are NULL.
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
 *
 * Sets one byte at @p start_index to @p value_char.
 *
 * @param[in,out] config_buffer Buffer to update.
 * @param[in]     start_index   Target offset.
 * @param[in]     value_char    Character to write.
 * @return true on success; false if @p config_buffer is NULL.
 */
bool update_char_field(char* config_buffer, u32 start_index, char value_char) {
    if (!config_buffer) return false;
    config_buffer[start_index] = value_char;
    return true;
}

/**
 * @brief Apply a config updater function to all entries depending on config type.
 *
 * For CONFIG_MAIN, iterates over MAX_AUTHORIZED_PHONES.
 * For CONFIG_ZONE, iterates over ZONE_COUNT.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     updater       Function to apply per entry.
 * @param[in]     type          Config type (CONFIG_MAIN or CONFIG_ZONE).
 * @return true if all calls returned true; false if any failed or inputs are invalid.
 */
static bool update_all_by_type(char* config_buffer,
                               config_setter_func_t updater,
                               ConfigType type)
{
    if (!config_buffer || !updater) return false;

    u8 count = 0;
    switch (type) {
        case CONFIG_MAIN:
            count = MAX_AUTHORIZED_PHONES;
            break;
        case CONFIG_ZONE:
            count = ZONE_COUNT;
            break;
        default:
            return false;
    }

    bool all_success = true;
    for (u8 i = 0; i < count; i++) {
        if (!updater(config_buffer, &i)) {
            all_success = false;
        }
    }
    return all_success;
}

// =============================================================================
// FIELD-SPECIFIC UPDATERS: MAIN CONFIG
// =============================================================================

/**
 * @brief Update phone number for a given index in config buffer.
 *
 * @param[in,out] config_string Raw config buffer (UFS format).
 * @param[in]     user_data    Pointer to u8 phone index.
 * @return true on success.
 */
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

/**
 * @brief Update primary password for a given phone index.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Pointer to u8 phone index.
 * @return true on success.
 */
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

/**
 * @brief Update enable flag for a given phone index.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Pointer to u8 phone index.
 * @return true on success.
 */
bool update_phone_enable_fixed(char* config_string, void* user_data) {
    const u8 phone_index = *(u8*)user_data;
    if (phone_index >= MAX_AUTHORIZED_PHONES) return false;
    char en_char = phone[phone_index].enable ? '1' : '0';
    return update_char_field(config_string, PHONE_ENABLE_START(phone_index), en_char);
}

/**
 * @brief Update secondary password in global config.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored (NULL).
 * @return true on success.
 */
bool update_second_pass(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.second_password,
        SECOND_PASSWORD_START,
        MIN_VALID_PASSWORD,
        MAX_VALID_PASSWORD
    );
}

/**
 * @brief Update battery alarm enable flag.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_alarm_bat_en(char* config_string, void* user_data) {
    char en_char = device_config.alarm_bat_en ? '1' : '0';
    return update_char_field(config_string, ALARM_BAT_EN_START, en_char);
}

/**
 * @brief Update device phone number.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_device_phone(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.device_phone,
        DEVICE_PHONE_START,
        MIN_VALID_PHONE,
        MAX_VALID_PHONE
    );
}

/**
 * @brief Update Android version string.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_android_ver(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.android_ver,
        ANDROID_VER_START,
        MIN_VALID_ANDROID,
        MAX_VALID_ANDROID
    );
}

/**
 * @brief Update IMEI string.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_imei(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.imei,
        IMEI_START,
        MIN_VALID_IMEI,
        MAX_VALID_IMEI
    );
}

/**
 * @brief Update server IP/domain.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_ip(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.ip,
        IP_START,
        MIN_VALID_IP,
        MAX_VALID_IP
    );
}

/**
 * @brief Update server port string.
 *
 * @param[in,out] config_string Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return true on success.
 */
bool update_port(char* config_string, void* user_data) {
    return update_string_field_fixed(
        config_string,
        device_config.port,
        PORT_START,
        1, 10
    );
}

// =============================================================================
// FIELD-SPECIFIC UPDATERS: ZONE CONFIG
// =============================================================================

/**
 * @brief Update zone name field in config buffer for a given zone index.
 *
 * @param[in,out] config_string Raw configuration buffer (UFS format).
 * @param[in]     user_data     Pointer to u8 zone index.
 * @return true on success; false if index is out of bounds or update fails.
 */
bool update_zone_name_fixed(char* config_string, void* user_data) {
    const u8 zone_index = *(u8*)user_data;
    if (zone_index >= ZONE_COUNT) return false;
    return update_string_field_fixed(
        config_string,
        zones[zone_index].name,
        ZONE_NAME_START(zone_index),
        MIN_VALID_ZONE_NAME,
        ZONE_NAME_LEN
    );
}

/**
 * @brief Update zone mode field in config buffer for a given zone index.
 *
 * Clamps invalid mode values to @ref ZONE_MODE_SECURITY before writing.
 *
 * @param[in,out] config_string Raw configuration buffer.
 * @param[in]     zone_data     Pointer to u8 zone index.
 * @return true on success; false if index is out of bounds or update fails.
 */
bool update_zone_mode(char* config_string, void* zone_data) {
    const u8 zone_index = *(u8*)zone_data;
    if (zone_index >= ZONE_COUNT) return false;
    char en_char = (zones[zone_index].mode < 0 || zones[zone_index].mode >= ZONE_MODE_MAX) ? ZONE_MODE_SECURITY : zones[zone_index].mode;
    return update_char_field(config_string, ZONE_MODE_START(zone_index), '0'+ en_char);
}

/**
 * @brief Update zone normal state field in config buffer for a given zone index.
 *
 * Converts boolean state to '1' (true) or '0' (false).
 *
 * @param[in,out] config_string Raw configuration buffer.
 * @param[in]     zone_data     Pointer to u8 zone index.
 * @return true on success; false if index is out of bounds or update fails.
 */
bool update_zone_normal_state(char* config_string, void* zone_data) {
    const u8 zone_index = *(u8*)zone_data;
    if (zone_index >= ZONE_COUNT) return false;
    char en_char = zones[zone_index].normal_state ? '1' : '0';
    return update_char_field(config_string, ZONE_NORMAL_STATE_START(zone_index), en_char);
}

/**
 * @brief Update zone semi-active policy field in config buffer for a given zone index.
 *
 * Converts boolean policy to '1' (allow) or '0' (block).
 *
 * @param[in,out] config_string Raw configuration buffer.
 * @param[in]     zone_data     Pointer to u8 zone index.
 * @return true on success; false if index is out of bounds or update fails.
 */
bool update_zone_semi_active_policy(char* config_string, void* zone_data) {
    const u8 zone_index = *(u8*)zone_data;
    if (zone_index >= ZONE_COUNT) return false;
    char en_char = zones[zone_index].semi_active_policy ? '1' : '0';
    return update_char_field(config_string, SEMI_ACTIVE_POLICY_START(zone_index), en_char);
}

/**
 * @brief Update global system alarm status field in config buffer.
 *
 * Clamps invalid enum values to @ref ALARM_STATUS_OPEN before writing.
 *
 * @param[in,out] config_string Raw configuration buffer.
 * @param[in]     user_data     Ignored (may be NULL).
 * @return true on success; false if update fails.
 */
bool update_AlarmStatus(char* config_string, void* user_data) {
    char en_alarm_status = (system_alarm_status < 0 || system_alarm_status >= ALARM_STATUS_MAX) ? ALARM_STATUS_OPEN : system_alarm_status;
    return update_char_field(config_string, ALARM_STATUS, '0' + en_alarm_status);
}


// =============================================================================
// BULK UPDATERS: MAIN CONFIG
// =============================================================================

/**
 * @brief Apply a config updater function to all authorized phone entries.
 *
 * Iterates over all phones and calls @p updater with index as user_data.
 * Continues on failure (does not short-circuit), returns overall success.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     updater       Function to apply per phone (e.g., @ref update_phone_number_fixed).
 * @return true if all calls returned true; false if any failed.
 */
static bool update_all_phones(char* config_buffer, config_setter_func_t updater) {
	update_all_by_type(config_buffer, updater, CONFIG_MAIN);
}

/**
 * @brief Bulk update all phone numbers in config buffer.
 *
 * @param[in,out] config_buffer Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_phones with @ref update_phone_number_fixed.
 */
bool update_all_phone_numbers(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_phone_number_fixed);
}

/**
 * @brief Bulk update all primary passwords in config buffer.
 *
 * @param[in,out] config_buffer Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_phones with @ref update_primary_password_fixed.
 */
bool update_all_phone_passwords(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_primary_password_fixed);
}

/**
 * @brief Bulk update all phone enable flags in config buffer.
 *
 * @param[in,out] config_buffer Raw config buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_phones with @ref update_phone_enable_fixed.
 */
bool update_all_phone_enables(char* config_buffer, void* user_data) {
    return update_all_phones(config_buffer, update_phone_enable_fixed);
}

// =============================================================================
// BULK UPDATERS: ZONE CONFIG
// =============================================================================

/**
 * @brief Apply a config updater function to all zones.
 *
 * Iterates over all zones and calls @p updater with zone index as user_data.
 * Does not short-circuit on failure — continues all iterations and returns overall success.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     updater       Function to apply per zone (e.g., @ref update_zone_name_fixed).
 * @return true if all calls returned true; false if any failed or inputs are invalid.
 */
static bool update_all_zones(char* config_buffer, config_setter_func_t updater) {
	return update_all_by_type(config_buffer, updater, CONFIG_ZONE);
}

/**
 * @brief Bulk update all zone names in config buffer.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_zones with @ref update_zone_name_fixed.
 */
bool update_all_zone_names(char* config_buffer, void* user_data) {
    return update_all_zones(config_buffer, update_zone_name_fixed);
}

/**
 * @brief Bulk update all zone modes in config buffer.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_zones with @ref update_zone_mode.
 */
bool update_all_zone_mode(char* config_buffer, void* user_data) {
    return update_all_zones(config_buffer, update_zone_mode);
}

/**
 * @brief Bulk update all zone normal states in config buffer.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_zones with @ref update_zone_normal_state.
 */
bool update_all_zone_normal_state(char* config_buffer, void* user_data) {
    return update_all_zones(config_buffer, update_zone_normal_state);
}

/**
 * @brief Bulk update all zone semi-active policies in config buffer.
 *
 * @param[in,out] config_buffer Raw configuration buffer.
 * @param[in]     user_data     Ignored.
 * @return Result of @ref update_all_zones with @ref update_zone_semi_active_policy.
 */
bool update_all_zone_semi_active_policy(char* config_buffer, void* user_data) {
    return update_all_zones(config_buffer, update_zone_semi_active_policy);
}

// =============================================================================
// STATIC LOADER FUNCTIONS: MAIN CONFIG
// =============================================================================

/**
 * @brief Load owner phone configuration (Phone[0]) from raw buffer.
 *
 * Parses phone number, primary password, and secondary password (UTF-16).
 * Validates lengths and applies defaults on failure.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format), or NULL.
 */
static void load_owner_phones(const char* data_read) {
    phone[0].enable = DEACTIVE;
    APP_DEBUG_TRACE;
    if (data_read == NULL) return;
    Ql_memset(second_password, 0, sizeof(second_password));
    Ql_memset(second_password_unicode, 0, sizeof(second_password_unicode));
    // Extract phone number at fixed offset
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
        // Extract secondary password (ASCII)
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
    } else {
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
 * @brief Load a single user phone configuration (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 *
 * Parses phone number, enable flag, and password. Applies validation and defaults.
 *
 * @param[in] data_read    Pointer to raw configuration buffer (UFS format), or NULL.
 * @param[in] phone_index  Index of the phone entry to load (must be ≥ 1).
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
    } else {
        Ql_strcpy(phone[phone_index].number, "9");
        phone[phone_index].password[0] = '\0';
    }
    APP_DEBUG("Phone[%d].Number: %s\r\n", phone_index, phone[phone_index].number);
    APP_DEBUG("Phone[%d].Enable: %u\r\n", phone_index, phone[phone_index].enable);
    APP_DEBUG("Phone[%d].Password: %s\r\n", phone_index, phone[phone_index].password);
}

/**
 * @brief Load all user phone configurations (indices 1 to MAX_AUTHORIZED_PHONES - 1).
 *
 * Invokes @ref load_user_phones for each user phone slot.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format), or NULL.
 */
static void load_users_phones(const char* data_read) {
    for (u8 i = 1; i < MAX_AUTHORIZED_PHONES; i++) {
        load_user_phones(data_read, i);
    }
}

/**
 * @brief Load global device configuration from raw buffer.
 *
 * Parses battery alarm flag, device phone, Android version, IMEI, IP, and port.
 * Applies validation and fallback defaults where appropriate.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format), or NULL.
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
// STATIC LOADER FUNCTIONS: ZONE CONFIG
// =============================================================================

/**
 * @brief Load configuration for a single zone by index from raw buffer.
 *
 * Parses zone name, mode, normal state, and semi-active policy using fixed offsets.
 * Validates name length and clamps invalid mode values to @ref ZONE_MODE_SECURITY.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format).
 * @param[in] index     Zone index (0-based, must be < ZONE_COUNT).
 */
static void load_zone(const char* data_read, u8 index) {
	char pin_buf[ZONE_PIN_LEN+1];
	parse_fixed_field(pin_buf, data_read, ZONE_PIN_START(index), ZONE_PIN_LEN);
	pin_buf[ZONE_PIN_LEN] = '\0';
	Enum_PinName pin_name = (Enum_PinName) Ql_atoi(pin_buf);
	if (pin_name >= PINNAME_END) {
	    pin_name = zone_pin_name_default[index];
	}
	zones[index].pin = pin_name;

    parse_fixed_field(zones[index].name, data_read, ZONE_NAME_START(index), ZONE_NAME_LEN);
    u32 len_zone_name = Ql_strlen(zones[index].name);
    if (len_zone_name <= MIN_VALID_ZONE_NAME || len_zone_name >= ZONE_NAME_LEN) {
        zones[index].name[0] = '\0';
    }
    zones[index].mode = data_read[ZONE_MODE_START(index)] - '0';
    if (zones[index].mode && zones[index].mode >= ZONE_MODE_MAX) {
        zones[index].mode = ZONE_MODE_SECURITY;
    }
    zones[index].normal_state = (data_read[ZONE_NORMAL_STATE_START(index)] == '1') ? 1 : 0;
    zones[index].semi_active_policy = (data_read[SEMI_ACTIVE_POLICY_START(index)] == '1') ? 1 : 0;

    APP_DEBUG("zones[%u].pin: %u\r\n", index, zones[index].pin);
    APP_DEBUG("zones[%u].name: %s\r\n", index, zones[index].name);
    APP_DEBUG("zones[%u].mode: %u\r\n", index, zones[index].mode);
    APP_DEBUG("zones[%u].normal_state: %u\r\n", index, zones[index].normal_state);
    APP_DEBUG("zones[%u].semi_active_policy: %u\r\n", index, zones[index].semi_active_policy);
}

/**
 * @brief Load global system alarm status from the end of the configuration buffer.
 *
 * Reads alarm status byte located at offset `ZONE_COUNT * ZONE_RECORD_SIZE`,
 * converts ASCII digit to @ref AlarmStatus enum, and logs result.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format).
 */
static void load_system_alarm_status(const char* data_read) {
    int alarm_offset = ZONE_COUNT * ZONE_RECORD_SIZE;
    char alarm_char = data_read[alarm_offset];
    system_alarm_status = (AlarmStatus)(alarm_char - '0');
    APP_DEBUG("system_alarm_status: %u\r\n", system_alarm_status);
}

/**
 * @brief Load all zone configurations and system alarm status.
 *
 * Iterates through all zones and calls @ref load_zone for each.
 * Finally, loads system-wide alarm status via @ref load_system_alarm_status.
 *
 * @param[in] data_read Pointer to raw configuration buffer (UFS format), or NULL.
 */
static void load_zones_config(const char* data_read) {
    APP_DEBUG_TRACE;
    if (data_read == NULL) return;
    for (u8 i = 0; i < ZONE_COUNT; i++) {
        load_zone(data_read, i);
    }
    load_system_alarm_status(data_read);
}

// =============================================================================
// PUBLIC CONFIGURATION LOADING FUNCTIONS
// =============================================================================

/**
 * @brief Parse configuration buffer into internal structures.
 *
 * Supports both main and zone configs. Falls back to hard-coded defaults if needed.
 *
 * @param[in] config_buffer Pointer to raw config buffer (UFS), or NULL.
 * @param[in] type          Configuration type: @ref CONFIG_MAIN or @ref CONFIG_ZONE.
 * @param[in] is_default    If true, config_buffer is ignored and defaults are applied.
 */
static void load_config_from_buffer(const char* config_buffer,
                                    ConfigType type,
                                    bool is_default)
{
    if (is_default) {
        APP_DEBUG("\r\n[CONFIG] Applying hard-coded default configuration.\r\n");
    } else {
        APP_DEBUG("\r\n[CONFIG] Parsing configuration from buffer:\r\n[%s]\r\n",
                  config_buffer ? config_buffer : "<NULL>");
    }
    if (type == CONFIG_MAIN) {
        // Reset main config structures
        Ql_memset(&phone, 0, sizeof(phone));
        Ql_memset(&device_config, 0, sizeof(device_config));
        // Load sub-sections
        load_owner_phones(config_buffer);
        load_users_phones(config_buffer);
        load_global_config(config_buffer);
    } else if (type == CONFIG_ZONE) {
        // Reset zone config
        Ql_memset(&zones, 0, sizeof(zones));
        // Load zone-specific data
        load_zones_config(config_buffer);
    }
    APP_DEBUG("[CONFIG] Loading completed.\r\n");
}

/**
 * @brief Load configuration generically from UFS or fallback to defaults.
 *
 * Checks file existence. If missing, saves and loads default config.
 * If present, loads and parses from UFS.
 *
 * @param[in] persistent_file Path to the persistent config file (e.g., "/main.cfg").
 * @param[in] default_cfg     Hard-coded default config string (UFS format).
 * @param[in] type            Configuration type (@ref CONFIG_MAIN or @ref CONFIG_ZONE).
 */
void load_config_generic(const char* persistent_file,
                         const char* default_cfg,
                         ConfigType type)
{
    APP_DEBUG_TRACE;
    APP_DEBUG("\r\n[CONFIG] Loading config from file: %s\r\n", persistent_file);
    char buffer_temp[MAIN_CONFIG_END] = {0};
    s32 ret = Ql_FS_Check(persistent_file);
    if (ret != QL_RET_OK) {
        APP_DEBUG("[CONFIG] File not found. Creating with default values.\r\n");
        if (save_array_to_ufs(persistent_file, default_cfg, Ql_strlen(default_cfg))) {
            APP_DEBUG("[CONFIG] Default config saved to UFS successfully.\r\n");
            load_config_from_buffer(default_cfg, type, true);
        } else {
            APP_DEBUG("[CONFIG] Failed to save default config to UFS!\r\n");
            load_config_from_buffer(NULL, type, true); // fallback: hard-coded defaults
        }
    } else {
        APP_DEBUG("[CONFIG] File exists. Loading from UFS...\r\n");
        load_array_from_ufs(persistent_file, buffer_temp, sizeof(buffer_temp));
        load_config_from_buffer(buffer_temp, type, false);
    }
}

/**
 * @brief Generate and load main configuration (phones, server, etc.).
 *
 * Constructs a default configuration string in fixed-width UFS format,
 * then calls @ref load_config_generic to persist/load it.
 *
 * @param[in] persistent_file Path to main config file (e.g., "/main.cfg").
 */
void load_main_config(const char* persistent_file) {
    // Mapping: Phone[i].Number,Phone[i].Password,Phone[i].Enable,...
    // ...Second_Password,AlarmBatEn,Device_Phone,Android_Ver,IMEI,IP,PORT
    char default_cfg[MAIN_CONFIG_END];
    memset(default_cfg, 0, sizeof(default_cfg));
    // Default phone data for 4 entries
    const char* phone_numbers[4] = {
        "09379315072",
        "09158052858",
        "",
        ""
    };
    const char* phone_passwords[4] = {
        "1234",
        "",
        "",
        ""
    };
    int phone_enable[4] = {1, 0, 0, 0};
    // Global defaults
    const char* second_password = "12345";
    int alarm_bat_en = 1;
    const char* device_phone = "";
    const char* android_ver = "0";
    const char* imei = "";
    const char* ip = "www.sayehgps.ir";
    const char* port = "13421";
    char* p = default_cfg;
    // Build phone records (fixed-width fields)
    for (int i = 0; i < 4; i++) {
        // Phone number (fixed width)
        memset(p, ' ', PHONE_NUMBER_LEN);
        int copy_len = strlen(phone_numbers[i]);
        if (copy_len > PHONE_NUMBER_LEN) copy_len = PHONE_NUMBER_LEN;
        memcpy(p, phone_numbers[i], copy_len);
        p += PHONE_NUMBER_LEN;
        *p++ = ',';
        // Password (fixed width)
        memset(p, ' ', PHONE_PASSWORD_LEN);
        copy_len = strlen(phone_passwords[i]);
        if (copy_len > PHONE_PASSWORD_LEN) copy_len = PHONE_PASSWORD_LEN;
        memcpy(p, phone_passwords[i], copy_len);
        p += PHONE_PASSWORD_LEN;
        *p++ = ',';
        // Enable flag
        *p++ = '0' + phone_enable[i];
        *p++ = ',';
    }
    // Remaining global fields
    // Second_Password
    memset(p, ' ', MAX_VALID_PASSWORD);
    int copy_len = strlen(second_password);
    if (copy_len > MAX_VALID_PASSWORD) copy_len = MAX_VALID_PASSWORD;
    memcpy(p, second_password, copy_len);
    p += MAX_VALID_PASSWORD;
    *p++ = ',';
    // AlarmBatEn
    *p++ = '0' + alarm_bat_en;
    *p++ = ',';
    // Device_Phone
    memset(p, ' ', PHONE_NUMBER_LEN);
    copy_len = strlen(device_phone);
    if (copy_len > PHONE_NUMBER_LEN) copy_len = PHONE_NUMBER_LEN;
    memcpy(p, device_phone, copy_len);
    p += PHONE_NUMBER_LEN;
    *p++ = ',';
    // Android_Ver (fixed 8 chars)
    memset(p, ' ', ANDROID_VER_LEN);
    copy_len = strlen(android_ver);
    if (copy_len > ANDROID_VER_LEN) copy_len = ANDROID_VER_LEN;
    memcpy(p, android_ver, copy_len);
    p += ANDROID_VER_LEN;
    *p++ = ',';
    // IMEI (16 chars max)
    memset(p, ' ', IMEI_LEN);
    copy_len = strlen(imei);
    if (copy_len > IMEI_LEN) copy_len = IMEI_LEN;
    memcpy(p, imei, copy_len);
    p += IMEI_LEN;
    *p++ = ',';
    // IP/Domain (32 chars)
    memset(p, ' ', IP_LEN);
    copy_len = strlen(ip);
    if (copy_len > IP_LEN) copy_len = IP_LEN;
    memcpy(p, ip, copy_len);
    p += IP_LEN;
    *p++ = ',';
    // PORT (8 chars)
    memset(p, ' ', PORT_LEN);
    copy_len = strlen(port);
    if (copy_len > PORT_LEN) copy_len = PORT_LEN;
    memcpy(p, port, copy_len);
    p += PORT_LEN;
    *p++ = ',';
    // Final load
    load_config_generic(persistent_file, default_cfg, CONFIG_MAIN);
}

/**
 * @brief Generate and load zone configuration.
 *
 * Constructs default zone config string in fixed-width format,
 * then invokes @ref load_config_generic for persistence.
 *
 * @param[in] persistent_file Path to zone config file (e.g., "/zone.cfg").
 */
void load_zone_config(const char* persistent_file) {
    // Mapping: zones[i].name,zones[i].mode,zones[i].normal_state,zones[i].semi_active_policy
    char default_cfg[ZONE_CONFIG_END];
    memset(default_cfg, 0, sizeof(default_cfg));
    const char* zone_names[ZONE_COUNT] = {
        "زون یک",
        "زون دو"
    };
    int zone_modes[ZONE_COUNT]    = {1, 0};
    int zone_states[ZONE_COUNT]   = {0, 0}; // ZONE_NORMALLY_OPEN = 0, ZONE_NORMALLY_CLOSED = 1
    int zone_policies[ZONE_COUNT] = {1, 1}; // ZONE_BLOCK_IN_SEMI_ACTIVE = 0, ZONE_ALLOW_IN_SEMI_ACTIVE = 1
    char* p = default_cfg;
    for (int i = 0; i < ZONE_COUNT; i++) {
        char pin_str[ZONE_PIN_LEN + 1];
        Ql_snprintf(pin_str, sizeof(pin_str), "%d", zone_pin_name_default[i]);
        memset(p, ' ', ZONE_PIN_LEN);
        int pin_len = Ql_strlen(pin_str);
        if (pin_len > ZONE_PIN_LEN) pin_len = ZONE_PIN_LEN;
        memcpy(p, pin_str, pin_len);
        p += ZONE_PIN_LEN;
        *p++ = ',';
        // Zone name (fixed 100 chars, space-padded)
        memset(p, ' ', ZONE_NAME_LEN);
        int copy_len = Ql_strlen(zone_names[i]);
        if (copy_len > ZONE_NAME_LEN) copy_len = ZONE_NAME_LEN;
        memcpy(p, zone_names[i], copy_len);
        p += ZONE_NAME_LEN;
        // mode
        *p++ = ',';
        *p++ = '0' + zone_modes[i];
        // normal_state
        *p++ = ',';
        *p++ = '0' + zone_states[i];
        // semi_active_policy
        *p++ = ',';
        *p++ = '0' + zone_policies[i];
        // Record delimiter
        *p++ = ',';
    }
    *p++ = '0' + ALARM_STATUS_OPEN;
    *p++ = ',';
    *p = '\0';

    APP_DEBUG("\r\n Zone Loaded: %s\r\n", default_cfg);

    load_config_generic(persistent_file, default_cfg, CONFIG_ZONE);
}

/**
 * @brief Load full device configuration (main + zone).
 *
 * Invokes @ref load_main_config and @ref load_zone_config sequentially.
 */
void load_device_config(void) {
    load_main_config(MAIN_CONFIG_FILE);
    load_zone_config(ZONE_CONFIG_FILE);
}

// =============================================================================
// CONFIGURATION FILE I/O FUNCTIONS
// =============================================================================

/**
 * @brief Load configuration from UFS file into buffer.
 *
 * Zero-initializes buffer, then reads from UFS.
 *
 * @param[in]     persistent_file Path to config file.
 * @param[out]    config_buffer   Output buffer (must be pre-allocated).
 * @param[in]     buffer_size     Size of config_buffer.
 * @return true on success; false on error or NULL inputs.
 */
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

/**
 * @brief Internal helper to load-modify-save config in one operation.
 *
 * Loads config from file (if @p load_from_file is true), applies @p setter_func,
 * then saves back to UFS if modification succeeded.
 *
 * @param[in,out] config_buffer Buffer to use (caller-managed).
 * @param[in]     buffer_size   Size of @p config_buffer.
 * @param[in]     persistent_file Path to config file.
 * @param[in]     setter_func   Function to update fields in buffer.
 * @param[in]     user_data     Passed to @p setter_func.
 * @param[in]     load_from_file If true, loads buffer before update.
 * @return true on full success (load → update → save); false otherwise.
 */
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

/**
 * @brief Save selected config field using in-memory buffer.
 *
 * Does **not** reload from file first.
 *
 * @param[in,out] buffer          Raw config buffer (must be pre-loaded).
 * @param[in]     persistent_file Target file path.
 * @param[in]     bufer_size      Size of config buffer.
 * @param[in]     setter_func     Field updater function.
 * @param[in]     user_data       Passed to @p setter_func.
 * @return Result of @ref save_config_internal with load_from_file = false.
 */
bool save_selected_config_from_string(char* buffer, const char* persistent_file, const u32 bufer_size, config_setter_func_t setter_func, void* user_data) {
    return save_config_internal(buffer, bufer_size, persistent_file, setter_func, user_data, false);
}

/**
 * @brief Save selected config field by loading from file, updating, and saving back.
 *
 * Safe for single-field updates (e.g., changing IMEI only).
 *
 * @param[in] persistent_file Path to config file.
 * @param[in] bufer_size      Buffer size for temporary config load.
 * @param[in] setter_func     Field updater function.
 * @param[in] user_data       Passed to @p setter_func.
 * @return Result of @ref save_config_internal with load_from_file = true.
 */
bool save_selected_config_from_file(const char* persistent_file, const u32 bufer_size, config_setter_func_t setter_func, void* user_data) {
    char buffer_temp[bufer_size];
    return save_config_internal(buffer_temp, bufer_size, persistent_file, setter_func, user_data, true);
}

/**
 * @brief Save full main configuration to UFS.
 *
 * Loads current config, applies **all** field updaters, and saves result.
 * Uses @ref save_selected_config_from_string for each field.
 *
 * @param[in] persistent_file Path to main config file.
 */
void save_main_config(char* persistent_file) {
    char buffer_temp[MAIN_CONFIG_END];
    if (!load_config_from_ufs(persistent_file, buffer_temp, MAIN_CONFIG_END)) {
        return;
    }
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_all_phone_numbers, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_all_phone_passwords, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_all_phone_enables, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_second_pass, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_alarm_bat_en, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_device_phone, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_android_ver, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_imei, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_ip, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, MAIN_CONFIG_END, update_port, NULL);
    APP_DEBUG("\r\n Buffer = %s\r\n", buffer_temp);
}

/**
 * @brief Save full zone configuration (all zones + system alarm status) to UFS.
 *
 * Loads current config, applies all zone and alarm status updaters, then saves.
 *
 * @param[in] persistent_file Path to zone config file (e.g., "/zone.cfg").
 */
void save_zone_config(char* persistent_file) {
    char buffer_temp[ZONE_CONFIG_END];
    if (!load_config_from_ufs(persistent_file, buffer_temp, ZONE_CONFIG_END)) {
        return;
    }
    save_selected_config_from_string(buffer_temp, persistent_file, ZONE_CONFIG_END, update_all_zone_names, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, ZONE_CONFIG_END, update_all_zone_mode, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, ZONE_CONFIG_END, update_all_zone_normal_state, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, ZONE_CONFIG_END, update_all_zone_semi_active_policy, NULL);
    save_selected_config_from_string(buffer_temp, persistent_file, ZONE_CONFIG_END, update_AlarmStatus, NULL);
    APP_DEBUG("\r\n Buffer = %s\r\n", buffer_temp);
}

// =============================================================================
// UTILITY FUNCTIONS
// =============================================================================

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
        APP_DEBUG("Failed to get IMEI after %u retries.\r\n", IMEI_MAX_RETRY);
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
        APP_DEBUG("Invalid IMEI length (%u digits)\r\n", j);
        return false;
    }
    // 💾 Persist to UFS only if new IMEI differs from current one (wear-leveling friendly)
    if (Ql_strcmp(device_config.imei, clean_imei) != 0) {
        Ql_strcpy(device_config.imei, clean_imei);  // Update in-memory config
        // Save via config layer (uses update_imei setter internally)
        if (!save_selected_config_from_file(MAIN_CONFIG_FILE, MAIN_CONFIG_END, update_imei, NULL)) {
            APP_DEBUG("Failed to save IMEI to UFS\r\n");
            return false;
        }
        APP_DEBUG("IMEI updated & saved: %s\r\n", device_config.imei);
    } else {
        APP_DEBUG("IMEI unchanged: %s\r\n", device_config.imei);
    }
    return true;
}
