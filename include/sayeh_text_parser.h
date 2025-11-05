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
 * @brief Extract command from SMS text (e.g., "CMD:ALARM ON" → "ALARM").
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
 * Example: sms_text = "PHONE:09123456789 TIME:1200", param_name = "PHONE" → value = "09123456789"
 *
 * @param[in]  sms_text     Full SMS message string.
 * @param[in]  param_name   Name of the parameter (e.g., "PHONE").
 * @param[out] value        Output buffer for the extracted value.
 * @param[in]  value_size   Size of the value buffer.
 * @return true if extraction succeeded, false otherwise.
 */
bool sms_extract_parameter(const char* sms_text, const char* param_name, char* value, u32 value_size);


u8 utf8_to_utf16_hex(char* dst, const char* src, u32 dst_size);

void Sy_strlcpy(char* des, const char* src, const u32 len);
void Sy_strlcat(char* des, const char* src, const u32 total_size);

#endif // SAYEH_TEXT_PARSER_H
