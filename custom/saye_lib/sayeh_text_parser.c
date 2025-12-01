#include "sayeh_text_parser.h"
#include "main_burglar_alarm.h"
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

// Converts UTF-8 string to UTF-16 hex string (e.g., "1" → "0031", "😀" → "D83DDE00")
// dst: output buffer (must be large enough: up to 8 * input_len + 1)
// src: input UTF-8 string
// dst_size: size of dst buffer in bytes
// Returns: 1 on success, 0 on failure (invalid UTF-8 or buffer too small)
u8 utf8_to_utf16_hex(char* dst, const char* src, u32 dst_size) {
//    if (!dst || !src || dst_size == 0) return 0;

    if (dst_size == 0) return 0;
    Ql_memset(dst,0,strlen(dst));
    Ql_memset(src,0,strlen(src));


    u32 src_i = 0;
    u32 dst_i = 0;

    while (src[src_i] != '\0') {
        u32 codepoint = 0;
        u8 byte = (u8)src[src_i];

        // Decode UTF-8
        if ((byte & 0x80) == 0) {
            codepoint = byte;
            src_i += 1;
        } else if ((byte & 0xE0) == 0xC0) {
            if ((src[src_i + 1] & 0xC0) != 0x80) return 0;
            codepoint = ((byte & 0x1F) << 6) | (src[src_i + 1] & 0x3F);
            src_i += 2;
        } else if ((byte & 0xF0) == 0xE0) {
            if ((src[src_i + 1] & 0xC0) != 0x80 || (src[src_i + 2] & 0xC0) != 0x80) return 0;
            codepoint = ((byte & 0x0F) << 12) | ((src[src_i + 1] & 0x3F) << 6) | (src[src_i + 2] & 0x3F);
            src_i += 3;
        } else if ((byte & 0xF8) == 0xF0) {
            if ((src[src_i + 1] & 0xC0) != 0x80 || (src[src_i + 2] & 0xC0) != 0x80 ||
                (src[src_i + 3] & 0xC0) != 0x80) return 0;
            codepoint = ((byte & 0x07) << 18) | ((src[src_i + 1] & 0x3F) << 12) |
                        ((src[src_i + 2] & 0x3F) << 6) | (src[src_i + 3] & 0x3F);
            src_i += 4;
        } else {
            return 0; // invalid UTF-8
        }

        // Encode as UTF-16 (hex string)
        if (codepoint <= 0xFFFF) {
            // BMP character
            if (dst_i + 4 >= dst_size) return 0;
            Ql_sprintf(dst + dst_i, "%04X", (u16)codepoint);
            dst_i += 4;
        } else {
            // Supplementary character → surrogate pair
            if (dst_i + 8 >= dst_size) return 0;
            codepoint -= 0x10000;
            u16 high_surrogate = 0xD800 + ((codepoint >> 10) & 0x3FF);
            u16 low_surrogate  = 0xDC00 + (codepoint & 0x3FF);
            Ql_sprintf(dst + dst_i, "%04X%04X", high_surrogate, low_surrogate);
            dst_i += 8;
        }
    }

    if (dst_i < dst_size) {
        dst[dst_i] = '\0';
        return 1;
    }
    return 0;
}

/**
 * @brief Converts UTF-8 string to UTF-16 hex using internal static buffer
 * @see ascii_to_utf16_hex() in utils.h for full documentation
 *
 * Implementation notes:
 *   - Uses static buffer to avoid heap allocation (critical for MC60)
 *   - Buffer size (512) chosen for SMS use case:
 *       160 GSM chars → max 120 UTF-8 chars → 960 hex digits → 961 bytes needed
 *       BUT: MC60 SMS segments limit Persian to ~70 chars → 560 hex digits (safe)
 *   - Returns NULL immediately on invalid input (defensive programming)
 */
char* ascii_to_utf16_hex(const char* src) {
    static char s_buf[512];
    if (src && utf8_to_utf16_hex(s_buf, src, sizeof(s_buf))) {
        return s_buf;
    }
    return NULL;
}

/**
 * @brief Safe string copy with guaranteed null-termination
 * @note  Implements POSIX strlcpy behavior for Quectel OpenCPU environment
 *
 * @param des   [OUT] Destination buffer (must be pre-allocated)
 * @param src   [IN]  Source null-terminated string
 * @param len   [IN]  Size of destination buffer in bytes (MUST be > 0)
 *
 * @warning - Critical: len MUST be ≥ 1 (otherwise des[-1] = '\0' causes buffer underflow)
 *           - Always null-terminates destination, even on truncation
 *           - Safer than Ql_strncpy() which doesn't guarantee null termination
 *
 * @behavior:
 *   - Copies at most (len-1) characters from src to des
 *   - Always adds null terminator at des[len-1]
 *   - If src length ≥ len: result is truncated but still null-terminated
 *   - If src length < len: copies entire string + null terminator
 *
 * @example:
 *   char buf[10];
 *   Sy_strlcpy(buf, "12345678901", 10); // buf = "123456789\0"
 */
void Sy_strlcpy(char* des, const char* src, const u32 len) {
    // Defensive programming: Prevent buffer underflow when len=0
    if (len == 0) return;

    // Copy up to (len-1) characters
    Ql_strncpy(des, src, len - 1);

    // GUARANTEED null termination at buffer end
    // Critical fix for Ql_strncpy() which leaves buffer unterminated on truncation
    des[len - 1] = '\0';
}

/**
 * @brief Safe string concatenation with buffer overflow protection
 * @note  Implements POSIX strlcat behavior for Quectel OpenCPU environment
 *
 * @param des         [IN/OUT] Destination buffer (MUST be null-terminated)
 * @param src         [IN]     Source string to append
 * @param total_size  [IN]     Total size of destination buffer in bytes
 *
 * @warning - Critical: des MUST be null-terminated before calling
 *           - total_size MUST match actual buffer size (not strlen(des))
 *           - Never use with uninitialized buffers
 *
 * @behavior:
 *   - Appends src to existing des string
 *   - Never writes beyond des[total_size-1]
 *   - Always null-terminates result
 *   - If insufficient space: truncates and null-terminates
 *   - More efficient than repeated strcat() (O(1) des length calculation)
 *
 * @example:
 *   char buf[20] = "Hello";
 *   Sy_strlcat(buf, " World!", 20); // buf = "Hello World!\0"
 *   Sy_strlcat(buf, " Extra text", 20); // buf = "Hello World! Extr\0" (truncated)
 */
void Sy_strlcat(char* des, const char* src, const u32 total_size) {
    // Calculate current string length in destination
    // Ql_strlen() is safe only if des is properly null-terminated
    u32 des_len = Ql_strlen(des);

    // Check for available space (need ≥1 byte for null terminator)
    if (des_len < total_size - 1) {
        // Append up to (total_size - des_len - 1) characters
        // Ql_strncat() handles null termination of appended segment
        Ql_strncat(des, src, total_size - des_len - 1);
    }

    // GUARANTEED null termination at absolute buffer end
    // Critical safety net in case:
    //   - des wasn't null-terminated initially
    //   - Ql_strncat() behavior changed in future SDK versions
    des[total_size - 1] = '\0';
}

/**
 * @brief Safe string copy with optional UTF-8 to UTF-16 conversion for Persian.
 *
 * Converts input string to UTF-16 hex format if language is Persian (LNG_FA),
 * otherwise copies as plain ASCII/UTF-8.
 *
 * @note Designed for Quectel OpenCPU environment where:
 *       - ascii_to_utf16_hex() returns static buffer (no free needed)
 *       - Ql_snprintf may fail with UTF-8 input
 *
 * @param dest Destination buffer (must be pre-allocated)
 * @param size Size of destination buffer in bytes (must be > 0)
 * @param lang Language: LNG_FA (Persian) or LNG_EN (English/others)
 * @param src Source string (UTF-8 encoded)
 * @return Number of characters written (excluding null terminator), or -1 on error
 */
int Sy_slprintf_fix(char* dest, int size, int lang, const char* src)
{
    // Safety checks
    if (!dest || size <= 0 || !src) {
        return -1;
    }

    int len = 0;

    if (lang == LNG_FA) {
        // Convert UTF-8 string to UTF-16 hex format for Persian SMS
        const char* utf16_hex = ascii_to_utf16_hex(src);
        if (utf16_hex) {
            len = Ql_snprintf(dest, size, "%s", utf16_hex);
        } else {
            len = 0;
        }
    } else {
        // Copy as plain string (for English/ASCII)
        len = Ql_snprintf(dest, size, "%s", src);
    }

    // Ensure null termination (critical for Quectel SMS functions)
    if (size > 0) {
        dest[size - 1] = '\0';
    }

    return len;
}








// Helper: بررسی whitespace
static inline bool is_whitespace(char c) {
    return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
}

char* Sy_trim_left(char* str, char ch) {
    if (!str) return NULL;

    char* start = str;
    u32 len = Ql_strlen(str);

    // پیدا کردن اولین کاراکتری که ch نیست
    while (*start == ch && len > 0) {
        start++;
        len--;
    }

    // اگر کل رشته ch بود → خالی کن
    if (len == 0) {
        str[0] = '\0';
        return str;
    }

    // جابه‌جایی in-place به چپ
    if (start != str) {
        Ql_memmove(str, start, len);
        str[len] = '\0';
    }

    return str;
}

char* Sy_trim_right(char* str, char ch) {
    if (!str) return NULL;

    u32 len = Ql_strlen(str);
    if (len == 0) return str;

    // پیدا کردن آخرین کاراکتری که ch نیست
    char* end = str + len - 1;
    while (end >= str && *end == ch) {
        end--;
        len--;
    }

    // null-terminate در موقعیت جدید
    str[len] = '\0';
    return str;
}

char* Sy_trim_both(char* str, char ch) {
    // ابتدا چپ، سپس راست
    Sy_trim_left(str, ch);
    Sy_trim_right(str, ch);
    return str;
}

char* Sy_trim_whitespace(char* str) {
    if (!str) return NULL;

    u32 len = Ql_strlen(str);
    if (len == 0) return str;

    // --- left trim ---
    char* start = str;
    while (*start && is_whitespace(*start)) {
        start++;
        len--;
    }

    // --- right trim ---
    char* end = str + len - 1;
    while (end >= start && is_whitespace(*end)) {
        end--;
        len--;
    }

    // جابه‌جایی in-place
    if (start != str) {
        Ql_memmove(str, start, len);
    }
    str[len] = '\0';

    return str;
}


/**
 * @brief Parses a fixed-width field from a raw buffer: copies substring and trims surrounding whitespace.
 *
 * Copies `len` bytes from `src + offset` into `dst`, then trims leading/trailing whitespace (space, \r, \n, \t).
 * If result is only whitespace, `dst` becomes empty string ("").
 *
 * @param[out] dst    Destination buffer (must be at least `len + 1` bytes for null termination).
 * @param[in]  src    Source buffer (e.g., raw UFS config string).
 * @param[in]  offset Start index of field in `src`.
 * @param[in]  len    Maximum field width (number of chars to copy).
 *
 * @note Uses `Sy_strlcpy()` and `Sy_trim_whitespace()` internally.
 * @note Does NOT validate `src` or `dst` — caller must ensure validity.
 */
void parse_fixed_field(char* dst, const char* src, u32 offset, u32 len) {
    // 1. Copy fixed-width substring (ensures null termination)
    Sy_strlcpy(dst, src + offset, len);

    // 2. Trim leading/trailing whitespace (space, \r, \n, \t)
    Sy_trim_whitespace(dst);
}
