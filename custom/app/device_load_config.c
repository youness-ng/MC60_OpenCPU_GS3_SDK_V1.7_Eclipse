#include "device_load_config.h"
#include "sayeh_text_parser.h"  // For extract_param_comma
#include "ql_stdlib.h"
#include "ql_common.h"
#include "ril.h"
#include "sayeh_ufs.h"
#include "sayeh_uart.h"

// Global array to hold up to 4 authorized phone entries (only index 0 is used in current logic)
authorized_phone_t Phone[4];

// Buffer for secondary password in ASCII format (max 14 chars + null terminator)
char Second_Pass[15] = {0};

// Buffer reserved for potential Unicode representation of secondary password (15 chars * 4 bytes per UTF-8 char)
char Second_Pass_unicode[15*4] = {0};

// Static function to parse and load authorized phone configuration from raw string data
static void load_authorized_phones(char* Data_Read_) {
    // Initialize Phone[0] with default disabled state
    Phone[0].En = Deactive;

    // Set default phone number and primary password
    Ql_strcpy(Phone[0].NO, "9");
    Ql_strcpy(Phone[0].Pass, "1234");

    // Clear secondary password buffers
    Ql_memset(Second_Pass, 0, sizeof(Second_Pass));
    Ql_memset(Second_Pass_unicode, 0, sizeof(Second_Pass_unicode));

    // Attempt to extract the phone number from the input string
    if (extract_param_comma(Data_Read_, "Phone[0].NO", Phone[0].NO, sizeof(Phone[0].NO))) {
        u32 len_no = Ql_strlen(Phone[0].NO);
        // Check if phone number length is within valid range (exclusive bounds)
        if (len_no > Min_Valid_Phone && len_no < Max_Valid_Phone) {
            Phone[0].En = Active;

            // Attempt to extract primary password
            if (!extract_param_comma(Data_Read_, "Phone[0].Pass", Phone[0].Pass, sizeof(Phone[0].Pass))) {
                Ql_strcpy(Phone[0].Pass, "1234"); // Use default if extraction fails
            } else {
                // Validate primary password length
                u32 len_pass = Ql_strlen(Phone[0].Pass);
                if (len_pass <= Min_Valid_Pass || len_pass >= Max_Valid_Pass) {
                    Ql_strcpy(Phone[0].Pass, "1234"); // Reset to default if invalid
                }
            }

            // Attempt to extract secondary password
            if (extract_param_comma(Data_Read_, "Second_Pass", Second_Pass, sizeof(Second_Pass))) {
                u32 len_sec = Ql_strlen(Second_Pass);
                if (len_sec > Min_Valid_Pass && len_sec < Max_Valid_Pass) {
                    // Note: This copies from Second_Pass_unicode to Second_Pass (as in original code)
                    Ql_strcpy(Second_Pass, Second_Pass_unicode);
                } else {
                    // Clear both buffers if secondary password length is invalid
                    Second_Pass[0] = '\0';
                    Second_Pass_unicode[0] = 0;
                }
            }
        }
    }

    // Debug output: print current configuration values
    APP_DEBUG("\r\n Phone[0].NO: %s\r\n", Phone[0].NO);
    APP_DEBUG("\r\n Phone[0].Pass: %s\r\n", Phone[0].Pass);
    APP_DEBUG("\r\n Second_Pass: %s\r\n", Second_Pass);
    APP_DEBUG("\r\n Second_Pass_unicode: %s\r\n", Second_Pass_unicode);
}

// Main function to load device configuration from UFS storage
void device_load_config(void) {
    // Clear the temporary buffer before reading from UFS
    Ql_memset(Buffer_Temp, 0, sizeof(Buffer_Temp));

    // Load saved configuration data from UFS file into Buffer_Temp
    load_array_from_ufs(PERSISTENT_FILE, Buffer_Temp, sizeof(Buffer_Temp));

    // Debug output: print raw data read from UFS
    APP_DEBUG("\r\n Memory: %s\r\n", Buffer_Temp);

    // Parse the loaded data and initialize phone configuration
    load_authorized_phones(Buffer_Temp);
}
