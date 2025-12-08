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

/* =============================================================================
 *  PHONE CONFIGURATION CONSTANTS
 * ============================================================================*/

// Maximum number of authorized phones supported
#define MAX_AUTHORIZED_PHONES       4

// Enable flag and field delimiter length
#define PHONE_ENABLE_LEN            1
#define FIELD_DELIM_LEN             1   // delimiter character (',')

// Total size of one phone record in raw buffer (including delimiters)
#define PHONE_RECORD_SIZE           (PHONE_NUMBER_LEN + PHONE_PASSWORD_LEN + PHONE_ENABLE_LEN + (3 * FIELD_DELIM_LEN))

// Start offsets for phone fields (for user index i)
#define PHONE_NUMBER_START(i)       ((i) * PHONE_RECORD_SIZE)
#define PHONE_PASSWORD_START(i)     (PHONE_NUMBER_START(i) 	 + MAX_VALID_PHONE + FIELD_DELIM_LEN)
#define PHONE_ENABLE_START(i)       (PHONE_PASSWORD_START(i) + MAX_VALID_PASSWORD + FIELD_DELIM_LEN)


// Total number of configurable zones
#define ZONE_COUNT					2

// Maximum length for zone name (including null terminator)
// Supports long Persian/UTF-8 names
#define ZONE_NAME_LEN				100
#define ZONE_MODE_LEN				1
#define ZONE_NORMAL_STATE_LEN		1
#define ZONE_SEMI_ACTIVE_POLICY_LEN	1

#define ZONE_RECORD_SIZE           (ZONE_NAME_LEN + ZONE_MODE_LEN + ZONE_NORMAL_STATE_LEN + ZONE_SEMI_ACTIVE_POLICY_LEN + (4 * FIELD_DELIM_LEN))

#define ZONE_NAME_START(i)			((i) * ZONE_RECORD_SIZE)
#define ZONE_MODE_START(i)     		(ZONE_NAME_START(i) + ZONE_NAME_LEN + FIELD_DELIM_LEN)
#define ZONE_NORMAL_STATE_START(i)	(ZONE_MODE_START(i) + ZONE_NORMAL_STATE_LEN + FIELD_DELIM_LEN)
#define SEMI_ACTIVE_POLICY_START(i)	(ZONE_NORMAL_STATE_START(i) + ZONE_NORMAL_STATE_LEN + FIELD_DELIM_LEN)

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
    ZONE_MODE_MAX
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

typedef enum {
    ALARM_STATUS_OPEN = 0,       ///< Disarmed
    ALARM_STATUS_LOCKED,         ///< Armed
    ALARM_STATUS_PARTIAL,        ///< Partially armed
    ALARM_STATUS_MAX
} AlarmStatus;


/**
 * @brief Zone configuration structure
 *
 * Holds static and dynamic configuration for a single zone.
 * Note: `name` is mutable at runtime (non-const), unlike the rest.
 */
typedef struct {
    Enum_PinName pin;                         ///< GPIO pin connected to the sensor
    char name[ZONE_NAME_LEN];             ///< Zone name (mutable at runtime, e.g., via SMS/config)
    ZoneMode zone_mode;                       ///< Operating mode (e.g., SECURITY, FIRE)
    ZoneNormalState normal_state;             ///< Expected resting state (NO/NC)
    ZoneSemiActivePolicy semi_active_policy;  ///< Behavior in semi-armed state
} ZoneInfo;

// --- External declarations ---

extern ZoneInfo zones[];

extern AlarmStatus system_alarm_status;

/* =============================================================================
 *  GLOBAL DEVICE CONFIGURATION OFFSETS
 * ============================================================================*/

// Field lengths (including null terminator)
#define PHONE_NUMBER_LEN            12
#define PHONE_PASSWORD_LEN          15
#define SECOND_PASSWORD_LEN         15
#define ALARM_BAT_EN_LEN            1
#define DEVICE_PHONE_LEN            12
#define ANDROID_VER_LEN             8
#define IMEI_LEN                    16
#define IP_LEN                      32
#define PORT_LEN                    10

// Start offsets (computed sequentially after phone records)
#define SECOND_PASSWORD_START       (PHONE_NUMBER_START(MAX_AUTHORIZED_PHONES))
#define ALARM_BAT_EN_START          (SECOND_PASSWORD_START + SECOND_PASSWORD_LEN + FIELD_DELIM_LEN)
#define DEVICE_PHONE_START          (ALARM_BAT_EN_START + ALARM_BAT_EN_LEN + FIELD_DELIM_LEN)
#define ANDROID_VER_START           (DEVICE_PHONE_START + DEVICE_PHONE_LEN + FIELD_DELIM_LEN)
#define IMEI_START                  (ANDROID_VER_START + ANDROID_VER_LEN + FIELD_DELIM_LEN)
#define IP_START                    (IMEI_START + IMEI_LEN + FIELD_DELIM_LEN)
#define PORT_START                  (IP_START + IP_LEN + FIELD_DELIM_LEN)

#define END_GARD_LEN				16
#define MAIN_CONFIG_END 			(PORT_START + PORT_LEN + END_GARD_LEN)

#define ALARM_STATUS_LEN			1
#define ALARM_STATUS				(ZONE_NAME_START(ZONE_COUNT))
#define ZONE_CONFIG_END 			(ALARM_STATUS + ALARM_STATUS_LEN + END_GARD_LEN)


// Phone number field length (11 digits + null terminator)
#define MIN_VALID_PHONE             8   // exclusive lower bound
#define MAX_VALID_PHONE             12  // exclusive upper bound

// Password field length (14 chars + null terminator)
#define MIN_VALID_PASSWORD          4   // inclusive lower bound
#define MAX_VALID_PASSWORD          15  // exclusive upper bound

// Android field length (7 chars + null terminator)
#define MIN_VALID_ANDROID			1	// exclusive lower bound
#define MAX_VALID_ANDROID			8	// exclusive upper bound

// IMEI field length (15 chars + null terminator)
#define MIN_VALID_IMEI          	14  // inclusive lower bound
#define MAX_VALID_IMEI          	16  // exclusive upper bound

// IP field length (31 chars + null terminator)
#define MIN_VALID_IP          		5  	// inclusive lower bound
#define MAX_VALID_IP          		32  // exclusive upper bound

// PORT field length (9 chars + null terminator)
#define MIN_VALID_PORT      		2  	// inclusive lower bound
#define MAX_VALID_PORT         		10  // exclusive upper bound

#define MIN_VALID_ZONE_NAME			1

/* =============================================================================
 *  MISCELLANEOUS CONSTANTS
 * ============================================================================*/

#define ACTIVE                      1
#define DEACTIVE                    0

/* =============================================================================
 *  DATA STRUCTURES
 * ============================================================================*/

/**
 * @brief Enum for phone enable status
 */
typedef enum {
    PHONE_DISABLED = 0,
    PHONE_ENABLED  = 1
} phone_status_t;

/**
 * @brief Structure for a single authorized phone entry
 */
typedef struct {
    char enable;                        ///< Enable status: ACTIVE (1) or DEACTIVE (0)
    char number[PHONE_NUMBER_LEN];      ///< Phone number (max 11 digits + null terminator)
    char password[PHONE_PASSWORD_LEN];  ///< Primary password (max 14 chars + null terminator)
} authorized_phone_t;

extern authorized_phone_t phone[MAX_AUTHORIZED_PHONES];
/**
 * @brief Global device configuration singleton
 */
typedef struct {
    char second_password[SECOND_PASSWORD_LEN];  ///< Secondary security password
    char alarm_bat_en;                          ///< Battery alarm enable (0/1)
    char device_phone[DEVICE_PHONE_LEN];        ///< Device phone number (if different)
    char android_ver[ANDROID_VER_LEN];          ///< Android version string
    char imei[IMEI_LEN];                        ///< IMEI (15 digits + null)
    char ip[IP_LEN];                            ///< Server IP address
    char port[PORT_LEN];                        ///< Server port (as string)
} device_config_t;

/* =============================================================================
 *  EXTERNAL DECLARATIONS & FUNCTION PROTOTYPES
 * ============================================================================*/

extern authorized_phone_t phone[MAX_AUTHORIZED_PHONES];
extern device_config_t device_config;
extern char second_password[SECOND_PASSWORD_LEN];
extern char second_password_unicode[SECOND_PASSWORD_LEN * 4];

// Define function pointer type for config updaters
typedef bool (*config_setter_func_t)(char* config_buffer, void* user_data);

bool get_imei(void);

/**
 * @brief Load configuration data from UFS file into a pre-allocated buffer.
 * @param persistent_file Path to the configuration file (e.g., "config.txt")
 * @param config_buffer   Pointer to destination buffer (must be at least buffer_size bytes)
 * @param buffer_size     Number of bytes to read (should match file size, e.g., MAIN_CONFIG_END)
 * @return true if loaded successfully, false otherwise
 */
bool load_config_from_ufs(const char* persistent_file, char* config_buffer, u32 buffer_size);

void load_main_config(const char* persistent_file);
void load_device_config(void);



/**
 * @brief Update config buffer and save to UFS file.
 * @param config_buffer     Pointer to config buffer (must be pre-loaded if from file)
 * @param buffer_size       Total size of config buffer (e.g., MAIN_CONFIG_END)
 * @param persistent_file   Path to UFS config file
 * @param setter_func       Function to update a field in the buffer
 * @param user_data         Data passed to setter function
 * @param load_from_file    If true, load buffer from file first
 */
static bool save_config_internal(
    char* config_buffer,
    u32 buffer_size,
    const char* persistent_file,
    config_setter_func_t setter_func,
    void* user_data,
    bool load_from_file
);

/**
 * @brief Update a specific field in the config buffer and save it back to UFS.
 * @param buffer            Config buffer containing data to update
 * @param persistent_file   Path to UFS config file
 * @param setter_func       Function to update a field in the buffer
 * @param user_data         Data passed to setter function
 */
bool save_selected_config_from_string(
    char* buffer,
    const char* persistent_file,
    const u32 bufer_size,
    config_setter_func_t setter_func,
    void* user_data
);

/**
 * @brief Load config from UFS, update a specific field, and save back to UFS.
 * @param persistent_file   Path to UFS config file
 * @param setter_func       Function to update a field in the buffer
 * @param user_data         Data passed to setter function
 */
bool save_selected_config_from_file(
    const char* persistent_file,
    const u32 bufer_size,
    config_setter_func_t setter_func,
    void* user_data
);

/**
 * @brief Save all configuration fields to UFS.
 * @param persistent_file Path to the UFS configuration file
 */
void save_main_config(char* persistent_file);


void save_zone_config(char* persistent_file);

#endif // DEVICE_CONFIG_H
