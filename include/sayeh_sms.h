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
#include "main_burglar_alarm.h" // For LanguageSetEnum

///***********************************************************************
// * MACRO DEFINITIONS
//************************************************************************/

/**
 * @brief Authorized phone number for SMS commands.
 */
#define OWNER_PHONE_NUMBER "+989379315072"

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

/**
 * @brief Structured SMS data container.
 */
typedef struct
{
    char message[CON_SMS_SEG_MAX_BYTE];                    /**< SMS content */
    char senderNumber[RIL_SMS_PHONE_NUMBER_MAX_LEN];       /**< Sender number */
    char dateTime[RIL_SMS_TIME_STAMP_STR_MAX_LEN];         /**< Timestamp */
    bool isValid;                                          /**< Validity flag */
} SmsData;

///***********************************************************************
// * EXTERNAL GLOBAL VARIABLES
//************************************************************************/

extern char Text[];                          /**< Sample ASCII SMS text */
extern char Text_FA[];                       /**< Sample Unicode SMS text (hex) */
extern ConSMSStruct g_asConSMSBuf[CON_SMS_BUF_MAX_CNT]; /**< Concatenated SMS buffer */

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
 * @brief Converts ASCII control codes (e.g., STX, DC1) to printable characters.
 * @param data   Buffer to process
 * @param length Max length to process
 */
extern void ConvertAsciiCodes(unsigned char* data, u16 length);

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

#endif // __SAYEH_SMS_H__
