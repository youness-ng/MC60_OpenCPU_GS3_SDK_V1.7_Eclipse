
#include "ql_type.h"
#include "ril.h"
#include "ril_sms.h"

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/
#define OWNER_PHONE_NUMBER "+989379315072\0"
#define CON_SMS_BUF_MAX_CNT   (1)
#define CON_SMS_SEG_MAX_CHAR  (160)
#define CON_SMS_SEG_MAX_BYTE  (4 * CON_SMS_SEG_MAX_CHAR)
#define CON_SMS_MAX_SEG       (7)

///***********************************************************************
// * STRUCT TYPE DEFINITIONS
//************************************************************************/
typedef struct
{
    u8 aData[CON_SMS_SEG_MAX_BYTE];
    u16 uLen;
} ConSMSSegStruct;

typedef struct
{
    u16 uMsgRef;
    u8 uMsgTot;
    ConSMSSegStruct asSeg[CON_SMS_MAX_SEG];
    bool abSegValid[CON_SMS_MAX_SEG];
} ConSMSStruct;

// تعریف ساختار برای ذخیره اطلاعات SMS
typedef struct {
    char message[CON_SMS_SEG_MAX_BYTE];
    char senderNumber[RIL_SMS_PHONE_NUMBER_MAX_LEN];
    char dateTime[RIL_SMS_TIME_STAMP_STR_MAX_LEN];
    bool isValid;
} SmsData;

///***********************************************************************
// * GLOBAL DATA DEFINITIONS
//************************************************************************/
extern char Text[];
extern char Text_FA[];
extern ConSMSStruct g_asConSMSBuf[CON_SMS_BUF_MAX_CNT];

///***********************************************************************
// * FUNCTION DECLARATIONS
//************************************************************************/
extern bool SendSMS(const char* message, const char* phoneNumber, LanguageSetEnum Language);
extern void SMS_Send_ascii(char* strTextMsg, char* strPhNum);
extern void SMS_Send_unicode(char* strTextMsg, char* strPhNum);
extern bool GetSMSDetails(u32 nIndex, SmsData *pSmsData, bool filterNumbers);

extern bool SMS_Initialize(void);
extern void Hdlr_RecvNewSMS(u32 nIndex, bool bAutoReply);
extern void SMS_TextMode_Read(u32 nIndex);
extern void SMS_TextMode_Send(void);
extern void SMS_PDUMode_Read(u32 nIndex);
extern void SMS_PDUMode_Send(void);


