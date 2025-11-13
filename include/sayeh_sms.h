/**
 * @file sayeh_sms.h
 * @brief SMS handling module for burglar alarm application.
 *
 * This header defines data structures, constants, and function prototypes
 * for sending, receiving, and processing SMS messages — including support
 * for concatenated (multi-part) SMS and number filtering.
 *
 * @author Naderi
 */

#ifndef __SAYEH_SMS_H__
#define __SAYEH_SMS_H__

#include "ql_type.h"        // For u8, u16, u32, bool, etc.
#include "ril.h"            // For APP_DEBUG, RIL types
#include "ril_sms.h"        // For RIL_SMS_PHONE_NUMBER_MAX_LEN, etc.


///***********************************************************************
// * MACRO DEFINITIONS
//************************************************************************/

/**
 * @brief Maximum number of concatenated SMS buffer entries.
 */
#define CON_SMS_BUF_MAX_CNT   (1)

/**
 * @brief Maximum characters per SMS segment (GSM 7-bit).
 */
#define CON_SMS_SEG_MAX_CHAR  (160)

/**
 * @brief Maximum bytes per SMS segment (UCS2: 4 bytes per char).
 */
#define CON_SMS_SEG_MAX_BYTE  (4 * CON_SMS_SEG_MAX_CHAR)

/**
 * @brief Maximum number of segments in a concatenated SMS.
 */
#define CON_SMS_MAX_SEG       (7)

///***********************************************************************
// * TYPE DEFINITIONS
//************************************************************************/

/**
 * @brief Represents a single segment of a concatenated SMS.
 */
typedef struct
{
    u8 aData[CON_SMS_SEG_MAX_BYTE];  /**< Segment payload */
    u16 uLen;                        /**< Actual length in bytes */
} ConSMSSegStruct;

/**
 * @brief Holds context for a full concatenated SMS message.
 */
typedef struct
{
    u16 uMsgRef;                     /**< Message reference ID */
    u8 uMsgTot;                      /**< Total number of segments */
    ConSMSSegStruct asSeg[CON_SMS_MAX_SEG];      /**< Segment data */
    bool abSegValid[CON_SMS_MAX_SEG];            /**< Segment validity flags */
} ConSMSStruct;


#define SMS_QUEUE_SIZE 4  // تعداد پیامک‌های قابل نگهداری (2, 4, 8 — توان 2 بهتر است)

/**
 * @brief Structured SMS data container.
 */
typedef struct
{
    char senderNumber[RIL_SMS_PHONE_NUMBER_MAX_LEN];       /**< Sender number */
    char dateTime[RIL_SMS_TIME_STAMP_STR_MAX_LEN];         /**< Timestamp */
    char message[CON_SMS_SEG_MAX_BYTE];                    /**< SMS content */
    bool isValid;                                          /**< Validity flag */
} SmsData;

///***********************************************************************
// * EXTERNAL GLOBAL VARIABLES
//************************************************************************/

extern ConSMSStruct g_asConSMSBuf[CON_SMS_BUF_MAX_CNT]; /**< Concatenated SMS buffer */

/**
 * @brief Global mutex ID for SMS transmission synchronization.
 *
 * Must be initialized once via Ql_OS_CreateMutex() before any SMS operation.
 * Value 0 indicates uninitialized state.
 *
 * Usage example:
 * @code
 * g_sms_mutex_id = Ql_OS_CreateMutex(NULL);
 * if (g_sms_mutex_id == 0) {  handle error }
 * @endcode
 */
extern int g_sms_mutex_id;

///***********************************************************************
// * FUNCTION DECLARATIONS
//************************************************************************/

/**
 * @brief Sends an SMS (supports GSM and UCS2 encoding).
 * @param message      Message content
 * @param phoneNumber  Destination number
 * @param Language     LNG_EN or LNG_FA
 * @return true on success
 */
extern bool SendSMS(const char* message, const char* phoneNumber, LanguageSetEnum Language);

/**
 * @brief Sends ASCII (GSM 7-bit) SMS.
 */
extern void SMS_Send_ascii(char* strTextMsg, char* strPhNum);

/**
 * @brief Sends Unicode (UCS2) SMS.
 */
extern void SMS_Send_unicode(char* strTextMsg, char* strPhNum);

/**
 * @brief Thread-safe SMS sending function.
 *
 * Copies input strings locally to prevent corruption during context switches,
 * then acquires a mutex to ensure exclusive access to the radio/SMS subsystem.
 *
 * @param[in] msg    Null-terminated message string. Must not be NULL.
 *                   Length should not exceed CON_SMS_SEG_MAX_BYTE - 1.
 * @param[in] phone  Null-terminated phone number string. Must not be NULL.
 *                   Should follow E.164 format (e.g., "+989123456789").
 * @param[in] lang   Language setting for encoding/UCS2 decision (if supported).
 *
 * @return true   if SMS transmission was initiated successfully.
 * @return false  if:
 *                - Mutex is uninitialized (g_sms_mutex_id == 0),
 *                - Any input is NULL,
 *                - Underlying SendSMS() failed.
 *
 * @warning This function is blocking: it waits indefinitely for the mutex.
 *          Do NOT call from ISR or time-critical contexts.
 *
 * @note Input strings are copied immediately upon entry to avoid race
 *       conditions with shared buffers (e.g., static/global SMS content).
 */
bool SendSMS_Safe(const char* msg, const char* phone, LanguageSetEnum lang);

/**
 * @brief Converts ASCII control codes (e.g., STX, DC1) to printable characters.
 * @param data   Buffer to process
 * @param length Max length to process
 */
extern void ConvertAsciiCodes(char* data, u16 length);

/**
 * @brief Reads and parses SMS from storage into structured data.
 * @param nIndex        SMS index (0-based)
 * @param pSmsData      Output structure
 * @param filterNumbers Enable number/keyword filtering
 * @return true if operation completed (even if SMS is blocked)
 */
extern bool GetSMSDetails(u32 nIndex, SmsData *pSmsData, bool filterNumbers);

/**
 * @brief Initializes SMS environment (deletes all messages).
 * @return true on success
 */
extern bool SMS_Initialize(void);

/**
 * @brief Handler for newly received SMS.
 * @param nIndex     SMS index
 * @param bAutoReply Enable auto-reply
 */
extern void Hdlr_RecvNewSMS(u32 nIndex, bool bAutoReply);

// SMS read/send helpers (mostly for debugging)
extern void SMS_TextMode_Read(u32 nIndex);
extern void SMS_TextMode_Send(void);
extern void SMS_PDUMode_Read(u32 nIndex);
extern void SMS_PDUMode_Send(void);

//---------------------------------------------------------------

/**
 * @file sms_queue.h
 * @brief Circular buffer interface for SMS message queuing
 * @note  Thread-safe for Quectel OpenCPU's cooperative RTOS (MC60/M66)
 *        No dynamic memory allocation - all operations use static buffer
 */



/**
 * @brief Push SMS message to circular buffer
 * @param sms [IN] Pointer to SmsData structure to enqueue
 * @return TRUE on success, FALSE if queue is full or sms is NULL
 * @note  - Copies SMS data (does not store pointer)
 *         - FIFO ordering guaranteed
 *         - O(1) constant time operation
 * @warning Caller must ensure sms points to valid SmsData structure
 */
bool SmsQueue_Push(const SmsData* sms);

/**
 * @brief Pop SMS message from circular buffer
 * @param out [OUT] Pointer to SmsData structure to receive dequeued message
 * @return TRUE on success, FALSE if queue is empty or out is NULL
 * @note  - Preserves FIFO order (first-in-first-out)
 *         - Caller must provide valid memory for 'out' parameter
 *         - O(1) constant time operation
 * @warning out buffer must be large enough for SmsData structure
 */
bool SmsQueue_Pop(SmsData* out);

/**
 * @brief Check if SMS queue is empty
 * @return TRUE if queue contains no messages, FALSE otherwise
 * @note  - O(1) constant time operation
 *         - Safer than comparing head/tail pointers (handles wrap-around)
 */
bool SmsQueue_IsEmpty(void);

/**
 * @brief Check if SMS queue is full
 * @return TRUE if queue has reached SMS_QUEUE_SIZE capacity, FALSE otherwise
 * @note  - O(1) constant time operation
 *         - Returns TRUE when g_count == SMS_QUEUE_SIZE
 */
bool SmsQueue_IsFull(void);

/**
 * @brief Get current number of messages in queue
 * @return Current message count (0 to SMS_QUEUE_SIZE)
 * @note  - O(1) constant time operation
 *         - Useful for debug logging and flow control
 * @example
 *   APP_DEBUG("SMS Queue: %d/%d messages\r\n",
 *             SmsQueue_Count(), SMS_QUEUE_SIZE);
 */
u32 SmsQueue_Count(void);

#endif // __SAYEH_SMS_H__
