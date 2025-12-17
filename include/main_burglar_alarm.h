#ifndef MAIN_BURGLAR_ALARM_H
#define MAIN_BURGLAR_ALARM_H

#include "ql_type.h"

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




//ALARM

typedef struct {
    u32 onTimeMs;
    u32 offTimeMs;
    u8 repeatCount;
} AlarmPattern;

// اولویت آژیر
typedef enum {
    ALARM_PRIORITY_NONE = 0,
    ALARM_PRIORITY_CHIME = 1,
    ALARM_PRIORITY_HIGH  = 2
} AlarmPriority;

// توابع عمومی
bool isTriggered(u8 i, u32 now);
//void StartAlarm(ZoneMode mode);
void CheckAlarm(void);
void StopAlarm(void);

#endif // MAIN_BURGLAR_ALARM_H
