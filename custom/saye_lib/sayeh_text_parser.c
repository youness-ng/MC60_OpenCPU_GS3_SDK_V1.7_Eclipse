#include "sayeh_text_parser.h"
#include "ql_stdlib.h"   // Ql_memcpy, Ql_strcpy, Ql_sprintf, etc.
#include "ql_common.h"   // u8, u16, u32, s32, bool, TRUE, FALSE
#include "ql_type.h"

extract_result_t extract_between_delimiters(
    char* output,
    u32 output_size,
    const char* input,
    u32 start_index,
    const char* start_delim,
    const char* end_delim,
    u32* next_index_out
) {
    // Validate input parameters
    if (!output || !input || !start_delim || output_size == 0) {
        return EXTRACT_ERROR_INVALID_PARAM;
    }

    // Search for the start delimiter from the given index
    const char* start_search = input + start_index;
    const char* start_ptr = Ql_strstr(start_search, start_delim);
    if (!start_ptr) {
        return EXTRACT_ERROR_DELIM_NOT_FOUND;
    }

    // Move pointer past the start delimiter
    start_ptr += Ql_strlen(start_delim);

    // Determine end position
    const char* end_ptr;
    u32 end_delim_len = 0;

    if (end_delim == NULL) {
        // Extract until end of string
        end_ptr = input + Ql_strlen(input);
    } else {
        // Search for end delimiter
        end_ptr = Ql_strstr(start_ptr, end_delim);
        end_delim_len = Ql_strlen(end_delim);
        if (!end_ptr) {
            // If not found, fall back to end of string
            end_ptr = input + Ql_strlen(input);
        }
    }

    // Calculate and clamp extraction length to avoid buffer overflow
    u32 extract_length = (u32)(end_ptr - start_ptr);
    if (extract_length >= output_size) {
        extract_length = output_size - 1;
    }

    // Copy and null-terminate
    if (extract_length > 0) {
        Ql_memcpy(output, start_ptr, extract_length);
    }
    output[extract_length] = '\0';

    // Optionally return the next index (useful for sequential parsing)
    if (next_index_out != NULL) {
        *next_index_out = (u32)((end_ptr + end_delim_len) - input);
    }

    return EXTRACT_OK;
}

bool extract_param_comma(const char* input, const char* param_name, char* value, u32 value_size) {
    if (!param_name || !input || !value || value_size == 0) {
        return false;
    }
    if (Ql_strlen(param_name) > 28) {
        return false; // prevent overflow in pattern
    }

    char pattern[32];
    Ql_snprintf(pattern, sizeof(pattern), "%s:", param_name);

    // First, try to extract up to comma
    extract_result_t res = text_extract_between(input, pattern, ",", value, value_size, NULL);
    if (res != EXTRACT_OK) {
        // If comma not found, extract until end of string
        res = text_extract_until_end(input, pattern, value, value_size, NULL);
    }
    return (res == EXTRACT_OK);
}

// Wrapper: extract between two delimiters from start of string
extract_result_t text_extract_between(
    const char* input,
    const char* start_delim,
    const char* end_delim,
    char* output,
    u32 output_size,
    u32* next_index_out
) {
    return extract_between_delimiters(
        output, output_size, input, 0, start_delim, end_delim, next_index_out
    );
}

// Wrapper: extract from start delimiter to end of string
extract_result_t text_extract_until_end(
    const char* input,
    const char* start_delim,
    char* output,
    u32 output_size,
    u32* next_index_out
) {
    return extract_between_delimiters(
        output, output_size, input, 0, start_delim, NULL, next_index_out
    );
}

// SMS helper: extract command after "CMD:"
bool sms_extract_command(const char* sms_text, char* command, u32 cmd_size) {
    return (text_extract_between(sms_text, "CMD:", " ", command, cmd_size, NULL) == EXTRACT_OK);
}

// SMS helper: extract value of a named parameter (e.g., "PHONE:12345")
bool sms_extract_parameter(const char* sms_text, const char* param_name, char* value, u32 value_size) {
    // Prevent buffer overflow in search_pattern
    if (!param_name || Ql_strlen(param_name) > 28) {
        return false; // 28 + ":" + null = 30 < 32
    }

    char search_pattern[32];
    Ql_snprintf(search_pattern, sizeof(search_pattern), "%s:", param_name);

    // First, try to extract up to next space
    extract_result_t res = text_extract_between(sms_text, search_pattern, " ", value, value_size, NULL);
    if (res != EXTRACT_OK) {
        // If space not found, extract until end of string
        res = text_extract_until_end(sms_text, search_pattern, value, value_size, NULL);
    }
    return (res == EXTRACT_OK);
}
