/**
 * @file device_load_config.h
 * @brief Persistent device configuration management (loaded from/saved to UFS).
 *
 * Handles parsing and storage of all device settings including:
 * - Authorized phones
 * - Security passwords (primary & secondary)
 * - Network settings (IP, PORT, IMEI)
 * - Zone configuration (names, modes, states)
 * - System-wide alarm status
 *
 * Configurations are stored in fixed-width, delimiter-separated format in UFS files.
 * Supports runtime mutation and atomic save/load via buffer-based I/O.
 */

#ifndef DEVICE_LOAD_CONFIG_H
#define DEVICE_LOAD_CONFIG_H

#include "ql_type.h"
#include "ril.h"        // For Enum_PinName (used in ZoneInfo)
#include <stdbool.h>

/* =============================================================================
 *  PHONE CONFIGURATION CONSTANTS
 * ============================================================================*/

/// Maximum number of authorized phones supported
#define MAX_AUTHORIZED_PHONES       4

/// Length of enable flag field (1 char: '0' or '1')
#define PHONE_ENABLE_LEN            1

/// Length of field delimiter (single comma ',')
#define FIELD_DELIM_LEN             1

/// Total size of one phone record in raw buffer (including delimiters)
#define PHONE_RECORD_SIZE           (PHONE_NUMBER_LEN + PHONE_PASSWORD_LEN + PHONE_ENABLE_LEN + (3 * FIELD_DELIM_LEN))

/// Start offset of phone number field for index `i`
#define PHONE_NUMBER_START(i)       ((i) * PHONE_RECORD_SIZE)

/// Start offset of phone password field for index `i`
#define PHONE_PASSWORD_START(i)     (PHONE_NUMBER_START(i) + PHONE_NUMBER_LEN + FIELD_DELIM_LEN)

/// Start offset of phone enable flag for index `i`
#define PHONE_ENABLE_START(i)       (PHONE_PASSWORD_START(i) + PHONE_PASSWORD_LEN + FIELD_DELIM_LEN)

/* =============================================================================
 *  ZONE CONFIGURATION CONSTANTS
 * ============================================================================*/

/// Total number of configurable security zones
#define ZONE_COUNT                  2

/// Length of zone pin field (2 digit char)
#define ZONE_PIN_LEN               	2

/// Maximum length for zone name (including null terminator)
/// Supports long Persian/UTF-8 names
#define ZONE_NAME_LEN               100

/// Length of zone mode field (1 digit char)
#define ZONE_MODE_LEN               1

/// Length of normal state field (1 digit char)
#define ZONE_NORMAL_STATE_LEN       1

/// Length of semi-active policy field (1 digit char)
#define ZONE_SEMI_ACTIVE_POLICY_LEN 1

/// Total size of one zone record in raw buffer (including delimiters)
#define ZONE_RECORD_SIZE            (ZONE_PIN_LEN + ZONE_NAME_LEN + \
									 ZONE_MODE_LEN + ZONE_NORMAL_STATE_LEN + \
                                     ZONE_SEMI_ACTIVE_POLICY_LEN + (5 * FIELD_DELIM_LEN))

/// Start offset of zone pin field for index `i`
#define ZONE_PIN_START(i)          ((i) * ZONE_RECORD_SIZE)

/// Start offset of zone name field for index `i`
#define ZONE_NAME_START(i)          (ZONE_PIN_START(i) + ZONE_PIN_LEN + FIELD_DELIM_LEN)

/// Start offset of zone mode field for index `i`
#define ZONE_MODE_START(i)          (ZONE_NAME_START(i) + ZONE_NAME_LEN + FIELD_DELIM_LEN)

/// Start offset of normal state field for index `i`
#define ZONE_NORMAL_STATE_START(i)  (ZONE_MODE_START(i) + ZONE_MODE_LEN + FIELD_DELIM_LEN)

/// Start offset of semi-active policy field for index `i`
#define SEMI_ACTIVE_POLICY_START(i) (ZONE_NORMAL_STATE_START(i) + ZONE_NORMAL_STATE_LEN + FIELD_DELIM_LEN)

/* =============================================================================
 *  ENUMERATIONS
 * ============================================================================*/

/**
 * @brief Zone operating mode (behavior type)
 *
 * Determines how the zone responds to sensor triggers,
 * depending on system armed state and priority.
 */
typedef enum {
    ZONE_MODE_DISABLED = 0,     ///< Disabled: no action on trigger
    ZONE_MODE_BYPASSABLE,       ///< Bypassable (Hidden): can be excluded before arming
    ZONE_MODE_CHIME,            ///< Chime: audible alert only (no alarm), typically in disarmed state
    ZONE_MODE_SECURITY,         ///< Security: triggers alarm only when system is armed
    ZONE_MODE_24H,              ///< 24-Hour: always active, regardless of arm/disarm state
    ZONE_MODE_FIRE,             ///< Fire: high-priority, immediate alarm, latching behavior
    ZONE_MODE_EMERGENCY,        ///< Emergency (Panic/Medical): highest priority, no entry/exit delay
    ZONE_MODE_MAX               ///< Sentinel value (invalid)
} ZoneMode;

/**
 * @brief Normal electrical state of the sensor
 *
 * Defines the resting state of the sensor circuit:
 * - Normally Open (NO): circuit closed on trigger (e.g., door opens → contact closes)
 * - Normally Closed (NC): circuit opened on trigger (e.g., door opens → contact opens)
 */
typedef enum {
    ZONE_NORMALLY_OPEN = 0,     ///< Normally Open (NO)
    ZONE_NORMALLY_CLOSED = 1    ///< Normally Closed (NC)
} ZoneNormalState;

/**
 * @brief Semi-active (Stay/Partial Arm) policy
 *
 * Controls whether the zone is active during semi-armed modes
 * (e.g., "Stay" mode when user is at home).
 */
typedef enum {
    ZONE_BLOCK_IN_SEMI_ACTIVE = 0,  ///< Zone is disabled in semi-active mode
    ZONE_ALLOW_IN_SEMI_ACTIVE = 1   ///< Zone remains active in semi-active mode
} ZoneSemiActivePolicy;

/**
 * @brief Global system alarm status
 *
 * Represents the overall security state of the device.
 */
typedef enum {
    ALARM_STATUS_OPEN = 0,       ///< Disarmed
    ALARM_STATUS_LOCKED,         ///< Fully armed
    ALARM_STATUS_PARTIAL,        ///< Partially armed (e.g., Stay mode)
    ALARM_STATUS_MAX             ///< Sentinel value (invalid)
} AlarmStatus;

/**
 * @brief Phone enable status enumeration
 */
typedef enum {
    PHONE_DISABLED = 0,  ///< Phone is inactive (ignored)
    PHONE_ENABLED  = 1   ///< Phone is active (can control system)
} phone_status_t;

/* =============================================================================
 *  FIELD LENGTH & VALIDATION CONSTANTS
 * ============================================================================*/

// Phone number: 11 digits max + null term
#define PHONE_NUMBER_LEN            12
#define MIN_VALID_PHONE             8   ///< exclusive lower bound (e.g., 9-digit numbers allowed)
#define MAX_VALID_PHONE             12  ///< exclusive upper bound

// Passwords: max 14 chars + null term
#define PHONE_PASSWORD_LEN          15
#define SECOND_PASSWORD_LEN         15
#define MIN_VALID_PASSWORD          4   ///< inclusive lower bound (e.g., "1234" valid)
#define MAX_VALID_PASSWORD          15  ///< exclusive upper bound

// Global config fields
#define ALARM_BAT_EN_LEN            1
#define DEVICE_PHONE_LEN            12
#define ANDROID_VER_LEN             8
#define IMEI_LEN                    16
#define IP_LEN                      32
#define PORT_LEN                    10

// Validation bounds
#define MIN_VALID_ANDROID           1   ///< exclusive (empty not allowed)
#define MAX_VALID_ANDROID           8   ///< exclusive
#define MIN_VALID_IMEI              14  ///< inclusive (15-digit IMEI)
#define MAX_VALID_IMEI              16  ///< exclusive
#define MIN_VALID_IP                5   ///< inclusive (e.g., "a.co")
#define MAX_VALID_IP                32  ///< exclusive
#define MIN_VALID_PORT              2   ///< inclusive (e.g., "80")
#define MAX_VALID_PORT              10  ///< exclusive

// Zone name validation
#define MIN_VALID_ZONE_NAME         1   ///< inclusive (non-empty)

// Status flags
#define ACTIVE                      1
#define DEACTIVE                    0

/* =============================================================================
 *  STRUCTURES
 * ============================================================================*/

/**
 * @brief Structure for a single authorized phone entry
 */
typedef struct {
    char enable;                        ///< Enable status: @ref ACTIVE (1) or @ref DEACTIVE (0)
    char number[PHONE_NUMBER_LEN];      ///< Phone number (null-terminated, max 11 digits)
    char password[PHONE_PASSWORD_LEN];  ///< Primary password (null-terminated, max 14 chars)
} authorized_phone_t;

/**
 * @brief Zone configuration structure
 *
 * Holds static and dynamic configuration for a single zone.
 * Note: `name` is mutable at runtime (non-const), unlike the rest.
 */
typedef struct {
    Enum_PinName pin;                         	///< GPIO pin connected to the sensor
    char name[ZONE_NAME_LEN];                 	///< Zone name (mutable at runtime, e.g., via SMS/config)
    ZoneMode mode;                      	  	///< Operating mode (e.g., @ref ZONE_MODE_SECURITY)
    ZoneNormalState normal_state;             	///< Expected resting state (@ref ZONE_NORMALLY_OPEN / @ref ZONE_NORMALLY_CLOSED)
    ZoneSemiActivePolicy semi_active_policy;	///< Behavior in semi-armed state
} ZoneInfo;

/**
 * @brief Global device configuration singleton
 */
typedef struct {
    char second_password[SECOND_PASSWORD_LEN];  ///< Secondary security password (ASCII)
    char alarm_bat_en;                          ///< Battery alarm enable: 0/1
    char device_phone[DEVICE_PHONE_LEN];        ///< Device phone number (if different from auth phones)
    char android_ver[ANDROID_VER_LEN];          ///< Android version string (e.g., "1.2.3")
    char imei[IMEI_LEN];                        ///< IMEI (15-digit, null-terminated)
    char ip[IP_LEN];                            ///< Server IP address or domain (null-terminated)
    char port[PORT_LEN];                        ///< Server port (as string, null-terminated)
} device_config_t;

/* =============================================================================
 *  GLOBAL CONFIGURATION OFFSETS (AFTER PHONE RECORDS)
 * ============================================================================*/

/// Start offset of secondary password field
#define SECOND_PASSWORD_START       (PHONE_NUMBER_START(MAX_AUTHORIZED_PHONES))

/// Start offset of battery alarm enable flag
#define ALARM_BAT_EN_START          (SECOND_PASSWORD_START + SECOND_PASSWORD_LEN + FIELD_DELIM_LEN)

/// Start offset of device phone field
#define DEVICE_PHONE_START          (ALARM_BAT_EN_START + ALARM_BAT_EN_LEN + FIELD_DELIM_LEN)

/// Start offset of Android version field
#define ANDROID_VER_START           (DEVICE_PHONE_START + DEVICE_PHONE_LEN + FIELD_DELIM_LEN)

/// Start offset of IMEI field
#define IMEI_START                  (ANDROID_VER_START + ANDROID_VER_LEN + FIELD_DELIM_LEN)

/// Start offset of server IP field
#define IP_START                    (IMEI_START + IMEI_LEN + FIELD_DELIM_LEN)

/// Start offset of server port field
#define PORT_START                  (IP_START + IP_LEN + FIELD_DELIM_LEN)

/// Length of trailing guard region (e.g., padding/checksum)
#define END_GARD_LEN                16

/// Total expected size of main config buffer (phones + globals + guard)
#define MAIN_CONFIG_END             (PORT_START + PORT_LEN + END_GARD_LEN)

/// Start offset of system alarm status (placed after all zone records)
#define ALARM_STATUS                (ZONE_NAME_START(ZONE_COUNT))

/// Total expected size of zone config buffer (zones + alarm status + guard)
#define ZONE_CONFIG_END             (ALARM_STATUS + 1 + END_GARD_LEN)  // +1 for ALARM_STATUS_LEN

/* =============================================================================
 *  EXTERNAL VARIABLE DECLARATIONS
 * ============================================================================*/

extern const Enum_PinName zone_pin_name_default[ZONE_COUNT];
extern authorized_phone_t phone[MAX_AUTHORIZED_PHONES];   ///< Global authorized phones array
extern device_config_t device_config;                      ///< Global device configuration
extern char second_password[SECOND_PASSWORD_LEN];         ///< Secondary password (ASCII)
extern char second_password_unicode[SECOND_PASSWORD_LEN * 4]; ///< UTF-16 hex representation
extern ZoneInfo zones[ZONE_COUNT];                         ///< Zone configuration array
extern AlarmStatus system_alarm_status;                    ///< Current global alarm status

/* =============================================================================
 *  FUNCTION TYPE DEFINITIONS
 * ============================================================================*/

/// Function pointer type for configuration field updaters
typedef bool (*config_setter_func_t)(char* config_buffer, void* user_data);

/* =============================================================================
 *  FUNCTION PROTOTYPES
 * ============================================================================*/

/**
 * @brief Load full device configuration (main + zone) from UFS.
 *
 * Invokes @ref load_main_config and @ref load_zone_config.
 */
void load_device_config(void);

/**
 * @brief Load main configuration (phones, passwords, server, etc.) from UFS.
 *
 * @param[in] persistent_file Path to main config file (e.g., "/main.cfg").
 */
void load_main_config(const char* persistent_file);

/**
 * @brief Load zone configuration (names, modes, policies) from UFS.
 *
 * @param[in] persistent_file Path to zone config file (e.g., "/zone.cfg").
 */
void load_zone_config(const char* persistent_file);

/**
 * @brief Load configuration data from UFS file into a pre-allocated buffer.
 *
 * Zero-initializes buffer, then reads from UFS. Used internally by save/load.
 *
 * @param[in]  persistent_file Path to config file.
 * @param[out] config_buffer   Destination buffer (caller-allocated).
 * @param[in]  buffer_size     Size of @p config_buffer (e.g., @ref MAIN_CONFIG_END).
 * @return true on success; false on I/O error or invalid input.
 */
bool load_config_from_ufs(const char* persistent_file, char* config_buffer, u32 buffer_size);

/**
 * @brief Save selected config field using in-memory buffer.
 *
 * Does **not** reload from file — assumes buffer is up-to-date.
 * Used for bulk updates after loading once.
 *
 * @param[in,out] buffer          Config buffer (pre-loaded).
 * @param[in]     persistent_file UFS file path (e.g., "/main.cfg").
 * @param[in]     bufer_size      Size of @p buffer (e.g., @ref MAIN_CONFIG_END).
 * @param[in]     setter_func     Field updater (e.g., @ref update_imei).
 * @param[in]     user_data       Data passed to @p setter_func.
 * @return true on success; false if setter or I/O fails.
 */
bool save_selected_config_from_string(
    char* buffer,
    const char* persistent_file,
    const u32 bufer_size,
    config_setter_func_t setter_func,
    void* user_data
);

/**
 * @brief Load config from UFS, update one field, and save back atomically.
 *
 * Safe for single-field updates (e.g., IMEI refresh).
 *
 * @param[in] persistent_file UFS config file path.
 * @param[in] bufer_size      Temporary buffer size (e.g., @ref MAIN_CONFIG_END).
 * @param[in] setter_func     Field updater function.
 * @param[in] user_data       Data for @p setter_func.
 * @return true on success; false if load/update/save fails.
 */
bool save_selected_config_from_file(
    const char* persistent_file,
    const u32 bufer_size,
    config_setter_func_t setter_func,
    void* user_data
);

/**
 * @brief Save full main configuration (all phones + globals) to UFS.
 *
 * Loads current config, applies all updaters, saves result.
 *
 * @param[in] persistent_file Path to main config file.
 */
void save_main_config(char* persistent_file);

/**
 * @brief Save full zone configuration (all zones + alarm status) to UFS.
 *
 * Loads current config, applies all zone/AlarmStatus updaters, saves.
 *
 * @param[in] persistent_file Path to zone config file.
 */
void save_zone_config(char* persistent_file);

/**
 * @brief Retrieve current IMEI from modem and persist to UFS if changed.
 *
 * Retries up to 2 times. Sanitizes response and validates 15-digit format.
 * Saves only if different from current (wear-leveling friendly).
 *
 * @return true on successful fetch and save; false otherwise.
 */
bool get_imei(void);

#endif // DEVICE_LOAD_CONFIG_H
