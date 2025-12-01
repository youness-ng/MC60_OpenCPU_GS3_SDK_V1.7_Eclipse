#ifndef SAYEH_TEXT_PARSER_H
#define SAYEH_TEXT_PARSER_H

#include "ql_type.h"
#include <stdbool.h>


#define Min_Valid_Phone 8
#define Max_Valid_Phone 12
#define Min_Valid_Pass  4
#define Max_Valid_Pass  15
#define Active          1
#define Deactive        0

/**
 * @brief Extraction result codes.
 */
typedef enum {
    EXTRACT_OK = 0,                     ///< Extraction succeeded
    EXTRACT_ERROR_INVALID_PARAM,        ///< Invalid input parameter (NULL pointer, zero buffer size, etc.)
    EXTRACT_ERROR_DELIM_NOT_FOUND,      ///< Start delimiter not found in input
    EXTRACT_ERROR_BUFFER_TOO_SMALL      ///< Output buffer too small (not currently used, reserved for future)
} extract_result_t;

/**
 * @brief Extract substring between two delimiters.
 *
 * If `end_delim` is NULL, extraction continues until the end of the input string.
 * The function searches for `start_delim` starting at `input + start_index`.
 *
 * @param[out] output          Buffer to store the extracted substring (must not be NULL).
 * @param[in]  output_size     Size of the output buffer (must be > 0).
 * @param[in]  input           Input string to parse (must not be NULL).
 * @param[in]  start_index     Index in `input` where search begins.
 * @param[in]  start_delim     Starting delimiter string (must not be NULL).
 * @param[in]  end_delim       Ending delimiter string (NULL means extract to end of string).
 * @param[out] next_index_out  Optional pointer to receive the index right after the end delimiter.
 *                             If `end_delim` is NULL, this will be the length of the input string.
 *                             Can be NULL if not needed.
 *
 * @return EXTRACT_OK on success, otherwise an error code.
 */
extract_result_t extract_between_delimiters(
    char* output,
    u32 output_size,
    const char* input,
    u32 start_index,
    const char* start_delim,
    const char* end_delim,
    u32* next_index_out
);

/**
 * @brief Extract parameter value terminated by comma or end of string.
 */
bool extract_param_comma(
	const char* input,
	const char* param_name,
	char* value,
	u32 value_size
);

/**
 * @brief Extract parameter value terminated by comma or end of string.
 */
bool extract_param_comma(
	const char* input,
	const char* param_name,
	char* value,
	u32 value_size
);

/**
 * @brief Convenience wrapper to extract from the beginning of the string with both delimiters.
 */
extract_result_t text_extract_between(
    const char* input,
    const char* start_delim,
    const char* end_delim,
    char* output,
    u32 output_size,
    u32* next_index_out
);

/**
 * @brief Convenience wrapper to extract from start delimiter until end of string.
 */
extract_result_t text_extract_until_end(
    const char* input,
    const char* start_delim,
    char* output,
    u32 output_size,
    u32* next_index_out
);

/**
 * @brief Extract command from SMS text (e.g., "CMD:ALARM ON" â†’ "ALARM").
 *
 * @param[in]  sms_text   Full SMS message string.
 * @param[out] command    Output buffer for the extracted command.
 * @param[in]  cmd_size   Size of the command buffer.
 * @return true if extraction succeeded, false otherwise.
 */
bool sms_extract_command(const char* sms_text, char* command, u32 cmd_size);

/**
 * @brief Extract a named parameter value from SMS text.
 *
 * Example: sms_text = "PHONE:09123456789 TIME:1200", param_name = "PHONE" â†’ value = "09123456789"
 *
 * @param[in]  sms_text     Full SMS message string.
 * @param[in]  param_name   Name of the parameter (e.g., "PHONE").
 * @param[out] value        Output buffer for the extracted value.
 * @param[in]  value_size   Size of the value buffer.
 * @return true if extraction succeeded, false otherwise.
 */
bool sms_extract_parameter(const char* sms_text, const char* param_name, char* value, u32 value_size);


/**
 * @brief Converts UTF-8 string to UTF-16 hex string (e.g., "سلام" → "0633064406270645")
 * @param dst      [OUT] Buffer for hex output (must be ≥ 4 * strlen(src) + 1)
 * @param src      [IN]  Null-terminated UTF-8 string
 * @param dst_size [IN]  Size of destination buffer in bytes
 * @return 1 on success, 0 on error (invalid UTF-8 or buffer overflow)
 *
 * @note  - Handles BMP characters (U+0000 to U+FFFF) and surrogate pairs (U+10000+)
 *         - Output is uppercase hex (e.g., "0633", not "0633")
 *         - Uses Ql_sprintf internally (safe for OpenCPU)
 */
u8 utf8_to_utf16_hex(char* dst, const char* src, u32 dst_size);

/**
 * @brief Converts UTF-8 string to UTF-16 hex using internal static buffer
 * @param src [IN] Null-terminated UTF-8 string
 * @return Pointer to static buffer containing hex string, or NULL on error
 *
 * @warning - Return value is valid ONLY until next function call
 *           - NOT thread-safe (but safe in OpenCPU's cooperative RTOS)
 *           - Max input: ~60 Arabic/Persian characters (output ≤ 480 bytes)
 *           - Buffer size: 512 bytes (sufficient for SMS messages)
 *
 * @example
 *   char* hex = ascii_to_utf16_hex("تست");
 *   if (hex) APP_DEBUG("Hex: %s\r\n", hex); // Output: "062A0633062A"
 */
char* ascii_to_utf16_hex(const char* src);

/**
 * @brief Safe string copy with length limitation (like POSIX strlcpy)
 * @param des         [OUT] Destination buffer
 * @param src         [IN]  Source string
 * @param len         [IN]  Maximum number of bytes to copy (including null terminator)
 * @note  Always null-terminates destination
 *        If src length ≥ len, copies (len-1) bytes + null terminator
 */
void Sy_strlcpy(char* des, const char* src, const u32 len);

/**
 * @brief Safe string concatenation with total buffer size check
 * @param des          [IN/OUT] Destination buffer (must be null-terminated)
 * @param src          [IN]     Source string to append
 * @param total_size   [IN]     Total size of destination buffer
 * @note  Preserves null termination
 *        If insufficient space, truncates and null-terminates
 */
void Sy_strlcat(char* des, const char* src, const u32 total_size);



int Sy_slprintf_fix(char* dest, int size, int lang, const char* src);





/**
 * @brief حذف کاراکتر مشخص از ابتدا و انتهای رشته (in-place)
 * @param str: رشته ورودی (باید mutable باشد — نه رشته literal)
 * @param ch: کاراکتری که باید حذف شود (مثلاً ' ' یا '0')
 * @return char*: اشاره‌گر به رشتهٔ trim شده (همان str)
 */
char* Sy_trim_both(char* str, char ch);

/**
 * @brief حذف کاراکتر مشخص فقط از ابتدا رشته (in-place)
 * @param str: رشته ورودی
 * @param ch: کاراکتر مورد نظر
 * @return char*: اشاره‌گر به رشتهٔ trim شده
 */
char* Sy_trim_left(char* str, char ch);

/**
 * @brief حذف کاراکتر مشخص فقط از انتها رشته (in-place)
 * @param str: رشته ورودی
 * @param ch: کاراکتر مورد نظر
 * @return char*: اشاره‌گر به رشتهٔ trim شده
 */
char* Sy_trim_right(char* str, char ch);

/**
 * @brief حذف whitespace (space, \t, \r, \n) از ابتدا و انتها (in-place)
 * @param str: رشته ورودی
 * @return char*: اشاره‌گر به رشتهٔ trim شده
 */
char* Sy_trim_whitespace(char* str);


void parse_fixed_field(char* dst, const char* src, u32 offset, u32 len);

#endif // SAYEH_TEXT_PARSER_H
