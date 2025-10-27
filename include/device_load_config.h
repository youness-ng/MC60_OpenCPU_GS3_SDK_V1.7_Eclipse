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
#define Min_Valid_Phone 8
#define Max_Valid_Phone 12

// Minimum and maximum valid lengths for password (Min inclusive, Max exclusive)
#define Min_Valid_Pass  4
#define Max_Valid_Pass  15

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
    char En;                ///< Enable status: Active (1) or Deactive (0)
    char NO[12];            ///< Phone number (max 11 digits + null terminator)
    char Pass[15];          ///< Primary password (max 14 chars + null terminator)
} authorized_phone_t;

// Maximum number of authorized phones supported (array size is 4)
#define MAX_AUTHORIZED_PHONES 4

// Function declaration for loading configuration from UFS
void device_load_config(void);

#endif // DEVICE_CONFIG_H
