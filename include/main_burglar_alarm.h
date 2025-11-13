#ifndef MAIN_BURGLAR_ALARM_H
#define MAIN_BURGLAR_ALARM_H

//#include "ql_type.h"

///***********************************************************************
// * MACRO CONSTANT DEFINITIONS
//************************************************************************/
#ifndef true
#define true    1
#endif

#ifndef false
#define false   0
#endif

//#define TASK_ID_SMS_ANALYZER 12
#define MSG_ID_SMS_AVAILABLE 0x1100


extern int g_sms_mutex_id;

///***********************************************************************
// * STRUCT TYPE DEFINITIONS
//************************************************************************/
typedef enum
{
    LNG_EN = 0,
    LNG_FA = 1
} LanguageSetEnum;

///***********************************************************************
// * MACRO FUNCTION DEFINITIONS
//************************************************************************/

#endif // MAIN_BURGLAR_ALARM_H
