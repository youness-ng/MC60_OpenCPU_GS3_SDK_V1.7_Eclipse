


// Quectel OpenCPU standard libraries
#include "ql_stdlib.h"
#include "ql_error.h"
#include "ql_trace.h"
#include "ql_uart.h"
#include "ql_system.h"
#include "ql_memory.h"

// RIL modules
#include "ril_util.h"

// Application modules
#include "main_burglar_alarm.h"
#include "device_load_config.h"
#include "sayeh_sms.h"
#include "sayeh_uart.h"


///***********************************************************************
// * GLOBAL DATA DEFINITIONS
//************************************************************************/

/**
 * @brief Buffer for managing concatenated SMS segments.
 */
ConSMSStruct g_asConSMSBuf[CON_SMS_BUF_MAX_CNT];

int g_sms_mutex_id = 0;  /**< Initialized to 0 (invalid) — must be set externally. */

/*****************************************************************************
 * FUNCTION
 *  ConSMSBuf_GetIndex
 *
 * DESCRIPTION
 *  This function is used to get available index in <pCSBuf>
 *
 * PARAMETERS
 *  <pCSBuf>     The SMS index in storage,it starts from 1
 *  <uCSMaxCnt>  TRUE: The module should reply a SMS to the sender; FALSE: The module only read this SMS.
 *  <pCon>       The pointer of 'ST_RIL_SMS_Con' data
 *
 * RETURNS
 *  -1:   FAIL! Can not get available index
 *  OTHER VALUES: SUCCESS.
 *
 * NOTE
 *  1. This is an internal function
 *****************************************************************************/
static s8 ConSMSBuf_GetIndex(ConSMSStruct *pCSBuf,u8 uCSMaxCnt,ST_RIL_SMS_Con *pCon)
{
	u8 uIdx = 0;

    if(    (NULL == pCSBuf) || (0 == uCSMaxCnt)
        || (NULL == pCon)
      )
    {
        APP_DEBUG("Enter ConSMSBuf_GetIndex,FAIL! Parameter is INVALID. pCSBuf:%x,uCSMaxCnt:%d,pCon:%x\r\n",pCSBuf,uCSMaxCnt,pCon);
        return -1;
    }

    if((pCon->msgTot) > CON_SMS_MAX_SEG)
    {
        APP_DEBUG("Enter ConSMSBuf_GetIndex,FAIL! msgTot:%d is larger than limit:%d\r\n",pCon->msgTot,CON_SMS_MAX_SEG);
        return -1;
    }

	for(uIdx = 0; uIdx < uCSMaxCnt; uIdx++)  //Match all exist records
	{
        if(    (pCon->msgRef == pCSBuf[uIdx].uMsgRef)
            && (pCon->msgTot == pCSBuf[uIdx].uMsgTot)
          )
        {
            return uIdx;
        }
	}

	for (uIdx = 0; uIdx < uCSMaxCnt; uIdx++)
	{
		if (0 == pCSBuf[uIdx].uMsgTot)  //Find the first unused record
		{
            pCSBuf[uIdx].uMsgTot = pCon->msgTot;
            pCSBuf[uIdx].uMsgRef = pCon->msgRef;

			return uIdx;
		}
	}

    APP_DEBUG("Enter ConSMSBuf_GetIndex,FAIL! No avail index in ConSMSBuf,uCSMaxCnt:%d\r\n",uCSMaxCnt);

	return -1;
}

/*****************************************************************************
 * FUNCTION
 *  ConSMSBuf_AddSeg
 *
 * DESCRIPTION
 *  This function is used to add segment in <pCSBuf>
 *
 * PARAMETERS
 *  <pCSBuf>     The SMS index in storage,it starts from 1
 *  <uCSMaxCnt>  TRUE: The module should reply a SMS to the sender; FALSE: The module only read this SMS.
 *  <uIdx>       Index of <pCSBuf> which will be stored
 *  <pCon>       The pointer of 'ST_RIL_SMS_Con' data
 *  <pData>      The pointer of CON-SMS-SEG data
 *  <uLen>       The length of CON-SMS-SEG data
 *
 * RETURNS
 *  FALSE:   FAIL!
 *  TRUE: SUCCESS.
 *
 * NOTE
 *  1. This is an internal function
 *****************************************************************************/
static bool ConSMSBuf_AddSeg(ConSMSStruct *pCSBuf,u8 uCSMaxCnt,u8 uIdx,ST_RIL_SMS_Con *pCon,u8 *pData,u16 uLen)
{
    u8 uSeg = 1;

    if(    (NULL == pCSBuf) || (0 == uCSMaxCnt)
        || (uIdx >= uCSMaxCnt)
        || (NULL == pCon)
        || (NULL == pData)
        || (uLen > (CON_SMS_SEG_MAX_CHAR * 4))
      )
    {
        APP_DEBUG("Enter ConSMSBuf_AddSeg,FAIL! Parameter is INVALID. pCSBuf:%x,uCSMaxCnt:%d,uIdx:%d,pCon:%x,pData:%x,uLen:%d\r\n",pCSBuf,uCSMaxCnt,uIdx,pCon,pData,uLen);
        return FALSE;
    }

    if((pCon->msgTot) > CON_SMS_MAX_SEG)
    {
        APP_DEBUG("Enter ConSMSBuf_GetIndex,FAIL! msgTot:%d is larger than limit:%d\r\n",pCon->msgTot,CON_SMS_MAX_SEG);
        return FALSE;
    }

    uSeg = pCon->msgSeg;
    pCSBuf[uIdx].abSegValid[uSeg-1] = TRUE;
    Ql_memcpy(pCSBuf[uIdx].asSeg[uSeg-1].aData,pData,uLen);
    pCSBuf[uIdx].asSeg[uSeg-1].uLen = uLen;

	return TRUE;
}

/*****************************************************************************
 * FUNCTION
 *  ConSMSBuf_IsIntact
 *
 * DESCRIPTION
 *  This function is used to check the CON-SMS is intact or not
 *
 * PARAMETERS
 *  <pCSBuf>     The SMS index in storage,it starts from 1
 *  <uCSMaxCnt>  TRUE: The module should reply a SMS to the sender; FALSE: The module only read this SMS.
 *  <uIdx>       Index of <pCSBuf> which will be stored
 *  <pCon>       The pointer of 'ST_RIL_SMS_Con' data
 *
 * RETURNS
 *  FALSE:   FAIL!
 *  TRUE: SUCCESS.
 *
 * NOTE
 *  1. This is an internal function
 *****************************************************************************/
static bool ConSMSBuf_IsIntact(ConSMSStruct *pCSBuf,u8 uCSMaxCnt,u8 uIdx,ST_RIL_SMS_Con *pCon)
{
    u8 uSeg = 1;

    if(    (NULL == pCSBuf)
        || (0 == uCSMaxCnt)
        || (uIdx >= uCSMaxCnt)
        || (NULL == pCon)
      )
    {
        APP_DEBUG("Enter ConSMSBuf_IsIntact,FAIL! Parameter is INVALID. pCSBuf:%x,uCSMaxCnt:%d,uIdx:%d,pCon:%x\r\n",pCSBuf,uCSMaxCnt,uIdx,pCon);
        return FALSE;
    }

    if((pCon->msgTot) > CON_SMS_MAX_SEG)
    {
        APP_DEBUG("Enter ConSMSBuf_GetIndex,FAIL! msgTot:%d is larger than limit:%d\r\n",pCon->msgTot,CON_SMS_MAX_SEG);
        return FALSE;
    }

	for (uSeg = 1; uSeg <= (pCon->msgTot); uSeg++)
	{
        if(FALSE == pCSBuf[uIdx].abSegValid[uSeg-1])
        {
            APP_DEBUG("Enter ConSMSBuf_IsIntact,FAIL! uSeg:%d has not received!\r\n",uSeg);
            return FALSE;
        }
	}

    return TRUE;
}

/*****************************************************************************
 * FUNCTION
 *  ConSMSBuf_ResetCtx
 *
 * DESCRIPTION
 *  This function is used to reset ConSMSBuf context
 *
 * PARAMETERS
 *  <pCSBuf>     The SMS index in storage,it starts from 1
 *  <uCSMaxCnt>  TRUE: The module should reply a SMS to the sender; FALSE: The module only read this SMS.
 *  <uIdx>       Index of <pCSBuf> which will be stored
 *
 * RETURNS
 *  FALSE:   FAIL!
 *  TRUE: SUCCESS.
 *
 * NOTE
 *  1. This is an internal function
 *****************************************************************************/
bool ConSMSBuf_ResetCtx(ConSMSStruct *pCSBuf,u8 uCSMaxCnt,u8 uIdx)
{
    if(    (NULL == pCSBuf) || (0 == uCSMaxCnt)
        || (uIdx >= uCSMaxCnt)
      )
    {
        APP_DEBUG("Enter ConSMSBuf_ResetCtx,FAIL! Parameter is INVALID. pCSBuf:%x,uCSMaxCnt:%d,uIdx:%d\r\n",pCSBuf,uCSMaxCnt,uIdx);
        return FALSE;
    }

    //Default reset
    Ql_memset(&pCSBuf[uIdx],0x00,sizeof(ConSMSStruct));

    //TODO: Add special reset here

    return TRUE;
}

/*****************************************************************************
 * FUNCTION
 *  SMS_Initialize
 *
 * DESCRIPTION
 *  Initialize SMS environment.
 *
 * PARAMETERS
 *  VOID
 *
 * RETURNS
 *  TRUE:  This function works SUCCESS.
 *  FALSE: This function works FAIL!
 *****************************************************************************/
bool SMS_Initialize(void)
{
    s32 iResult = 0;
    u8  nCurrStorage = 0;
    u32 nUsed = 0;
    u32 nTotal = 0;

    // Set SMS storage:
    // By default, short message is stored into SIM card. You can change the storage to ME if needed, or
    // you can do it again to make sure the short message storage is SIM card.
    #if 0
    {
        iResult = RIL_SMS_SetStorage(RIL_SMS_STORAGE_TYPE_SM,&nUsed,&nTotal);
        if (RIL_ATRSP_SUCCESS != iResult)
        {
            APP_DEBUG("Fail to set SMS storage, cause:%d\r\n", iResult);
            return FALSE;
        }
        APP_DEBUG("<-- Set SMS storage to SM, nUsed:%u,nTotal:%u -->\r\n", nUsed, nTotal);

        iResult = RIL_SMS_GetStorage(&nCurrStorage, &nUsed ,&nTotal);
        if(RIL_ATRSP_SUCCESS != iResult)
        {
            APP_DEBUG("Fail to get SMS storage, cause:%d\r\n", iResult);
            return FALSE;
        }
        APP_DEBUG("<-- Check SMS storage: curMem=%d, used=%d, total=%d -->\r\n", nCurrStorage, nUsed, nTotal);
    }
    #endif

    // Enable new short message indication
    // By default, the auto-indication for new short message is enalbed. You can do it again to
    // make sure that the option is open.
    #if 0
    {
        iResult = Ql_RIL_SendATCmd("AT+CNMI=2,1",Ql_strlen("AT+CNMI=2,1"),NULL,NULL,0);
        if (RIL_AT_SUCCESS != iResult)
        {
            APP_DEBUG("Fail to send \"AT+CNMI=2,1\", cause:%d\r\n", iResult);

            return FALSE;
        }
        APP_DEBUG("<-- Enable new SMS indication -->\r\n");
    }
    #endif

    // Delete all existed short messages (if needed)
    iResult = RIL_SMS_DeleteSMS(0, RIL_SMS_DEL_ALL_MSG);
    if (iResult != RIL_AT_SUCCESS)
    {
        APP_DEBUG("Fail to delete all messages, iResult=%d,cause:%d\r\n", iResult, Ql_RIL_AT_GetErrCode());
        return FALSE;

    }
    APP_DEBUG("Delete all existed messages\r\n");

    return TRUE;
}

void SMS_TextMode_Read(u32 nIndex)
{
    s32 iResult;
    ST_RIL_SMS_TextInfo *pTextInfo = NULL;
    ST_RIL_SMS_DeliverParam *pDeliverTextInfo = NULL;
    ST_RIL_SMS_SubmitParam *pSubmitTextInfo = NULL;
    LIB_SMS_CharSetEnum eCharSet = LIB_SMS_CHARSET_GSM;

    pTextInfo = Ql_MEM_Alloc(sizeof(ST_RIL_SMS_TextInfo));
    if (NULL == pTextInfo)
    {
        return;
    }

    Ql_memset(pTextInfo,0x00,sizeof(ST_RIL_SMS_TextInfo));
    iResult = RIL_SMS_ReadSMS_Text(nIndex, eCharSet, pTextInfo);
    if (iResult != RIL_AT_SUCCESS)
    {
        Ql_MEM_Free(pTextInfo);
        APP_DEBUG("< Fail to read PDU SMS, cause:%d >\r\n", iResult);
        return;
    }
    if (RIL_SMS_STATUS_TYPE_INVALID == (pTextInfo->status))
    {
        APP_DEBUG("<-- SMS[index=%d] doesn't exist -->\r\n", nIndex);
        return;
    }

    // Resolve the read short message
    if (LIB_SMS_PDU_TYPE_DELIVER == (pTextInfo->type))
    {
        pDeliverTextInfo = &((pTextInfo->param).deliverParam);
        APP_DEBUG("<-- Read short message (index:%u) with charset %d -->\r\n", nIndex, eCharSet);

        if(FALSE == pDeliverTextInfo->conPres) //Normal SMS
        {
            APP_DEBUG(
                "short message info: \r\n\tstatus:%u \r\n\ttype:%u \r\n\talpha:%u \r\n\tsca:%s \r\n\toa:%s \r\n\tscts:%s \r\n\tdata length:%u\r\ncp:0,cy:0,cr:0,ct:0,cs:0\r\n",
                    (pTextInfo->status),
                    (pTextInfo->type),
                    (pDeliverTextInfo->alpha),
                    (pTextInfo->sca),
                    (pDeliverTextInfo->oa),
                    (pDeliverTextInfo->scts),
                    (pDeliverTextInfo->length)
           );
        }
        else
        {
            APP_DEBUG(
                "short message info: \r\n\tstatus:%u \r\n\ttype:%u \r\n\talpha:%u \r\n\tsca:%s \r\n\toa:%s \r\n\tscts:%s \r\n\tdata length:%u\r\ncp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                    (pTextInfo->status),
                    (pTextInfo->type),
                    (pDeliverTextInfo->alpha),
                    (pTextInfo->sca),
                    (pDeliverTextInfo->oa),
                    (pDeliverTextInfo->scts),
                    (pDeliverTextInfo->length),
                    pDeliverTextInfo->con.msgType,
                    pDeliverTextInfo->con.msgRef,
                    pDeliverTextInfo->con.msgTot,
                    pDeliverTextInfo->con.msgSeg
           );
        }

        APP_DEBUG("\r\n\tmessage content:");
        APP_DEBUG("%s\r\n",(pDeliverTextInfo->data));
        APP_DEBUG("\r\n");
    }
    else if (LIB_SMS_PDU_TYPE_SUBMIT == (pTextInfo->type))
    {// short messages in sent-list of drafts-list
    } else {
        APP_DEBUG("<-- Unkown short message type! type:%d -->\r\n", (pTextInfo->type));
    }
    Ql_MEM_Free(pTextInfo);
}


void SMS_PDUMode_Read(u32 nIndex)
{
    s32 iResult;
    ST_RIL_SMS_PDUInfo *pPDUInfo = NULL;

    pPDUInfo = Ql_MEM_Alloc(sizeof(ST_RIL_SMS_PDUInfo));
    if (NULL == pPDUInfo)
    {
        return;
    }

    iResult = RIL_SMS_ReadSMS_PDU(nIndex, pPDUInfo);
    if (RIL_AT_SUCCESS != iResult)
    {
        Ql_MEM_Free(pPDUInfo);
        APP_DEBUG("< Fail to read PDU SMS, cause:%d >\r\n", iResult);
        return;
    }

    do
    {
        if (RIL_SMS_STATUS_TYPE_INVALID == (pPDUInfo->status))
        {
            APP_DEBUG("<-- SMS[index=%d] doesn't exist -->\r\n", nIndex);
            break;
        }

        APP_DEBUG("<-- Send Text SMS[index=%d] successfully -->\r\n", nIndex);
        APP_DEBUG("status:%u,data length:%u\r\n", (pPDUInfo->status), (pPDUInfo->length));
        APP_DEBUG("data = %s\r\n",(pPDUInfo->data));
    } while(0);

    Ql_MEM_Free(pPDUInfo);
}

void SMS_PDUMode_Send(void)
{
    s32 iResult;
    u32 nMsgRef;
    char pduStr[] = "1234923asdf";
    iResult = RIL_SMS_SendSMS_PDU(pduStr, sizeof(pduStr), &nMsgRef);
    if (RIL_AT_SUCCESS != iResult)
    {
        APP_DEBUG("< Fail to send PDU SMS, cause:%d >\r\n", iResult);
        return;
    }
    APP_DEBUG("< Send PDU SMS successfully, MsgRef:%u >\r\n", nMsgRef);

}

/*****************************************************************************
 * FUNCTION
 *  Hdlr_RecvNewSMS
 *
 * DESCRIPTION
 *  The handler function of new received SMS.
 *
 * PARAMETERS
 *  <nIndex>     The SMS index in storage,it starts from 1
 *  <bAutoReply> TRUE: The module should reply a SMS to the sender;
 *               FALSE: The module only read this SMS.
 *
 * RETURNS
 *  VOID
 *
 * NOTE
 *  1. This is an internal function
 *****************************************************************************/
void Hdlr_RecvNewSMS(u32 nIndex, bool bAutoReply)
{
    s32 iResult = 0;
    u32 uMsgRef = 0;
    ST_RIL_SMS_TextInfo *pTextInfo = NULL;
    ST_RIL_SMS_DeliverParam *pDeliverTextInfo = NULL;
    char aPhNum[RIL_SMS_PHONE_NUMBER_MAX_LEN] = {0,};
    const char aReplyCon[] = {"Module has received SMS."};
    bool bResult = FALSE;

    pTextInfo = Ql_MEM_Alloc(sizeof(ST_RIL_SMS_TextInfo));
    if (NULL == pTextInfo)
    {
        APP_DEBUG("%s/%d:Ql_MEM_Alloc FAIL! size:%u\r\n", sizeof(ST_RIL_SMS_TextInfo), __func__, __LINE__);
        return;
    }
    Ql_memset(pTextInfo, 0x00, sizeof(ST_RIL_SMS_TextInfo));
    iResult = RIL_SMS_ReadSMS_Text(nIndex, LIB_SMS_CHARSET_GSM, pTextInfo);
    if (iResult != RIL_AT_SUCCESS)
    {
        Ql_MEM_Free(pTextInfo);
        APP_DEBUG("Fail to read text SMS[%d], cause:%d\r\n", nIndex, iResult);
        return;
    }

    if ((LIB_SMS_PDU_TYPE_DELIVER != (pTextInfo->type)) || (RIL_SMS_STATUS_TYPE_INVALID == (pTextInfo->status)))
    {
        Ql_MEM_Free(pTextInfo);
        APP_DEBUG("WARNING: NOT a new received SMS.\r\n");
        return;
    }

    pDeliverTextInfo = &((pTextInfo->param).deliverParam);

    if(TRUE == pDeliverTextInfo->conPres)  //Receive CON-SMS segment
    {
        s8 iBufIdx = 0;
        u8 uSeg = 0;
        u16 uConLen = 0;

        iBufIdx = ConSMSBuf_GetIndex(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,&(pDeliverTextInfo->con));
        if(-1 == iBufIdx)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_GetIndex FAIL! Show this CON-SMS-SEG directly!\r\n");

            APP_DEBUG(
                "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u,cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                    (pTextInfo->status),
                    (pTextInfo->type),
                    (pDeliverTextInfo->alpha),
                    (pTextInfo->sca),
                    (pDeliverTextInfo->oa),
                    (pDeliverTextInfo->scts),
                    (pDeliverTextInfo->length),
                    pDeliverTextInfo->con.msgType,
                    pDeliverTextInfo->con.msgRef,
                    pDeliverTextInfo->con.msgTot,
                    pDeliverTextInfo->con.msgSeg
            );
            APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

            Ql_MEM_Free(pTextInfo);

            return;
        }

        bResult = ConSMSBuf_AddSeg(
                    g_asConSMSBuf,
                    CON_SMS_BUF_MAX_CNT,
                    iBufIdx,
                    &(pDeliverTextInfo->con),
                    (pDeliverTextInfo->data),
                    (pDeliverTextInfo->length)
        );
        if(FALSE == bResult)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_AddSeg FAIL! Show this CON-SMS-SEG directly!\r\n");

            APP_DEBUG(
                "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u,cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                (pTextInfo->status),
                (pTextInfo->type),
                (pDeliverTextInfo->alpha),
                (pTextInfo->sca),
                (pDeliverTextInfo->oa),
                (pDeliverTextInfo->scts),
                (pDeliverTextInfo->length),
                pDeliverTextInfo->con.msgType,
                pDeliverTextInfo->con.msgRef,
                pDeliverTextInfo->con.msgTot,
                pDeliverTextInfo->con.msgSeg
            );
            APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

            Ql_MEM_Free(pTextInfo);

            return;
        }

        bResult = ConSMSBuf_IsIntact(
                    g_asConSMSBuf,
                    CON_SMS_BUF_MAX_CNT,
                    iBufIdx,
                    &(pDeliverTextInfo->con)
        );
        if(FALSE == bResult)
        {
            APP_DEBUG(
                "Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_IsIntact FAIL! Waiting. cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                pDeliverTextInfo->con.msgType,
                pDeliverTextInfo->con.msgRef,
                pDeliverTextInfo->con.msgTot,
                pDeliverTextInfo->con.msgSeg
            );

            Ql_MEM_Free(pTextInfo);

            return;
        }

        //Show the CON-SMS
        APP_DEBUG(
            "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s",
            (pTextInfo->status),
            (pTextInfo->type),
            (pDeliverTextInfo->alpha),
            (pTextInfo->sca),
            (pDeliverTextInfo->oa),
            (pDeliverTextInfo->scts)
        );

        uConLen = 0;
        for(uSeg = 1; uSeg <= pDeliverTextInfo->con.msgTot; uSeg++)
        {
            uConLen += g_asConSMSBuf[iBufIdx].asSeg[uSeg-1].uLen;
        }

        APP_DEBUG(",data length:%u",uConLen);
        APP_DEBUG("\r\n"); //Print CR LF

        for(uSeg = 1; uSeg <= pDeliverTextInfo->con.msgTot; uSeg++)
        {
            APP_DEBUG("data = %s ,len = %d",
                g_asConSMSBuf[iBufIdx].asSeg[uSeg-1].aData,
                g_asConSMSBuf[iBufIdx].asSeg[uSeg-1].uLen
            );
        }

        APP_DEBUG("\r\n"); //Print CR LF

        //Reset CON-SMS context
        bResult = ConSMSBuf_ResetCtx(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,iBufIdx);
        if(FALSE == bResult)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_ResetCtx FAIL! iBufIdx:%d\r\n",iBufIdx);
        }

        Ql_MEM_Free(pTextInfo);

        return;
    }

    APP_DEBUG("<-- RIL_SMS_ReadSMS_Text OK. eCharSet:LIB_SMS_CHARSET_GSM,nIndex:%u -->\r\n",nIndex);
    APP_DEBUG("status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u\r\n",
        pTextInfo->status,
        pTextInfo->type,
        pDeliverTextInfo->alpha,
        pTextInfo->sca,
        pDeliverTextInfo->oa,
        pDeliverTextInfo->scts,
        pDeliverTextInfo->length);
    APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

    Ql_strcpy(aPhNum, pDeliverTextInfo->oa);
    Ql_MEM_Free(pTextInfo);

    if (bAutoReply)
    {
        if (!Ql_strstr(aPhNum, "10086"))  // Not reply SMS from operator
        {
            APP_DEBUG("<-- Replying SMS... -->\r\n");
            iResult = RIL_SMS_SendSMS_Text(aPhNum, Ql_strlen(aPhNum),LIB_SMS_CHARSET_GSM,(u8*)aReplyCon,Ql_strlen(aReplyCon),&uMsgRef);
            if (iResult != RIL_AT_SUCCESS)
            {
                APP_DEBUG("RIL_SMS_SendSMS_Text FAIL! iResult:%u\r\n",iResult);
                return;
            }
            APP_DEBUG("<-- RIL_SMS_SendTextSMS OK. uMsgRef:%d -->\r\n", uMsgRef);
        }
    }
    return;
}


//=====================================================================================
// CUSTOM APPLICATION LOGIC
//=====================================================================================

/**
 * @brief Converts ASCII control codes to printable characters
 *
 * This function converts:
 * - ASCII 2 (STX - Start of Text) to '$' (ASCII 36)
 * - ASCII 17 (DC1 - Device Control 1) to '_' (ASCII 95)
 * - Stops processing if null terminator (0) is encountered
 *
 * This is useful for displaying or logging data that contains control characters
 *
 * @param data      Pointer to the data buffer to process
 * @param length    Maximum length to process (safety limit)
 *
 * @return void
 */
void ConvertAsciiCodes(char* data, u16 length)
{
    // Process each character in the buffer
    for (u16 i = 0; i < length; i++) {
        switch (data[i]) {
            case 2:   // STX (Start of Text) â†’ '$'
                data[i] = '$';
                break;
            case 17:  // DC1 (Device Control 1) â†’ '_'
                data[i] = '_';
                break;
            case 0:   // Null terminator - stop processing
                return;
        }
    }
}

/******************************************************************************
 * FUNCTION
 *  SendSMS
 *
 * DESCRIPTION
 *  Sends an SMS to the specified phone number with the given message.
 *  Supports both GSM (English) and UCS2 (Unicode/Farsi) encoding.
 *  Automatically handles long messages by splitting into multiple segments.
 *
 * PARAMETERS
 *  phoneNumber : Destination phone number (e.g., "+98937XXXXXXX")
 *  message     : Text message to send
 *  isUnicode   : TRUE for Unicode/Farsi messages, FALSE for GSM/English
 *
 * RETURNS
 *  TRUE  : SMS sent successfully
 *  FALSE : Failed to send SMS
 ******************************************************************************/

bool SendSMS(const char* message, const char* phoneNumber, LanguageSetEnum Language)
{
    // Configuration constants
    const u16 SINGLE_SMS_MAX_LEN_GSM = 160;
    const u16 SINGLE_SMS_MAX_LEN_UNICODE = 70;
    const u16 SEGMENT_MAX_LEN_GSM = 153;
    const u16 SEGMENT_MAX_LEN_UNICODE = 268;

    // Set parameters based on encoding type
    u16 singleSmsMaxLen = Language == LNG_EN ? SINGLE_SMS_MAX_LEN_GSM : SINGLE_SMS_MAX_LEN_UNICODE;
    u8 charset = Language == LNG_EN ? LIB_SMS_CHARSET_GSM : LIB_SMS_CHARSET_UCS2;
    u16 segmentMaxLen = Language == LNG_EN ? SEGMENT_MAX_LEN_GSM : SEGMENT_MAX_LEN_UNICODE;

    // Input validation
    if (phoneNumber == NULL || message == NULL)
    {
        APP_DEBUG("<-- SendSMS: Invalid input parameters -->\r\n");
        return FALSE;
    }

    u16 messageLength = Ql_strlen(message);
    if (messageLength == 0)
    {
        APP_DEBUG("<-- SendSMS: Empty message -->\r\n");
        return FALSE;
    }

    s32 operationResult;
    u32 messageReference;

    APP_DEBUG("<-- Sending SMS to %s (length=%d, unicode=%d) -->\r\n",
              phoneNumber, messageLength, Language);

    // Single segment SMS (short message)
    if (messageLength <= singleSmsMaxLen)
    {
        operationResult = RIL_SMS_SendSMS_Text(
            (char*)phoneNumber,
            Ql_strlen(phoneNumber),
            charset,
            (u8*)message,
            messageLength,
            &messageReference
        );

        if (operationResult == RIL_AT_SUCCESS)
        {
            APP_DEBUG("<-- SMS sent successfully! Message Reference: %u -->\r\n", messageReference);
            return TRUE;
        }
        else
        {
            APP_DEBUG("<-- SMS send failed! Error code: %d -->\r\n", operationResult);
            return FALSE;
        }
    }

    // Multi-segment SMS (long message)
    u8 totalSegments = (messageLength + segmentMaxLen - 1) / segmentMaxLen;
    u8 concatenatedMsgRef = 0x01; //isUnicode ? 53 : 52; // Different references for Unicode vs GSM

    ST_RIL_SMS_SendExt sendExtension;
    Ql_memset(&sendExtension, 0, sizeof(sendExtension));
    sendExtension.conPres = TRUE;
    sendExtension.con.msgType = 0xFF;
    sendExtension.con.msgRef = concatenatedMsgRef;
    sendExtension.con.msgTot = totalSegments;

    APP_DEBUG("<-- Long SMS detected: %d segments required, message reference: %d -->\r\n",
              totalSegments, concatenatedMsgRef);

    const char* currentSegmentStart = message;
    u16 remainingLength = messageLength;

    for (u8 currentSegment = 1; currentSegment <= totalSegments; currentSegment++)
    {
        // Calculate current segment length
        u16 currentSegmentLength = (remainingLength > segmentMaxLen) ? segmentMaxLen : remainingLength;
        sendExtension.con.msgSeg = currentSegment;

        // Retry mechanism (3 attempts with delay)
        bool sendSuccessful = FALSE;
        u8 attemptCount = 0;
        const u8 MAX_ATTEMPTS = 3;
        const u32 RETRY_DELAY_MS = 3000;

        do
        {
            operationResult = RIL_SMS_SendSMS_Text_Ext(
                (char*)phoneNumber,
                Ql_strlen(phoneNumber),
                charset,
                (char*)currentSegmentStart,
                currentSegmentLength,
                &messageReference,
                &sendExtension
            );

            if (operationResult != RIL_AT_SUCCESS)
            {
                APP_DEBUG("<-- Segment %d/%d send failed! Error: %d, attempt %d/%d -->\r\n",
                         currentSegment, totalSegments, operationResult,
                         attemptCount + 1, MAX_ATTEMPTS);
//                Ql_Sleep(RETRY_DELAY_MS);
                attemptCount++;
            }
            else
            {
                sendSuccessful = TRUE;
                break;
            }
        } while (attemptCount < MAX_ATTEMPTS);

        if (!sendSuccessful)
        {
            APP_DEBUG("<-- Failed to send segment %d after %d attempts -->\r\n",
                     currentSegment, MAX_ATTEMPTS);
            return FALSE;
        }

        APP_DEBUG("<-- Segment %d/%d sent successfully (Reference: %u, Length: %d) -->\r\n",
                 currentSegment, totalSegments, messageReference, currentSegmentLength);

        // Move to next segment
        currentSegmentStart += currentSegmentLength;
        remainingLength -= currentSegmentLength;

//        // Optional: Small delay between segments
//        if (currentSegment < totalSegments)
//        {
//            Ql_Sleep(300);
//        }
    }

    APP_DEBUG("<-- All %d segments sent successfully -->\r\n", totalSegments);
    return TRUE;
}

// Send English SMS message using GSM 7-bit encoding
void SMS_Send_ascii(char* strTextMsg, char* strPhNum)
{
	SendSMS(strTextMsg, strPhNum, LNG_EN);
}

// Send Persian SMS message using UCS-2 Unicode encoding
void SMS_Send_unicode(char* strTextMsg, char* strPhNum)
{
	SendSMS(strTextMsg, strPhNum, LNG_FA);
}


/******************************************************************************
 * FUNCTION
 *  IsNumberAllowed
 *
 * DESCRIPTION
 *  Checks if the provided phone number is in the allowed numbers list
 *  Performs partial matching to handle different number formats
 *
 * PARAMETERS
 *  phoneNumber : Phone number string to check against allowed list
 *
 * RETURNS
 *  TRUE  : Number is in allowed list
 *  FALSE : Number is not in allowed list or input is NULL
 ******************************************************************************/
bool IsNumberAllowed(const char* phoneNumber)
{
    // Validate input parameter
    if(phoneNumber == NULL) return false;

    // Iterate through all allowed numbers and check for partial match
    for(int i = 0; i < MAX_AUTHORIZED_PHONES; i++) {
        if(Ql_strstr(phoneNumber, phone[i].number) != NULL) {
            return true;
        }
    }
    return false;
}

/******************************************************************************
 * FUNCTION
 *  GetSMSDetails
 *
 * DESCRIPTION
 *  Comprehensive SMS extraction function that reads SMS from device storage
 *  and parses it into structured data. The function handles:
 *  - Regular single-part SMS messages
 *  - Multi-part concatenated SMS (CON-SMS) with automatic reassembly
 *  - Both GSM 7-bit and UCS-2 encoding detection
 *  - Sender information, message content, and timestamp extraction
 *  - Phone number filtering to accept only authorized senders
 *  - Fast exit for unauthorized numbers to optimize performance
 *
 * PARAMETERS
 *  nIndex        : Zero-based index of SMS in device storage (0, 1, 2, ...)
 *  pSmsData      : Pointer to pre-allocated SmsData structure for output
 *  filterNumbers : Boolean flag to enable number filtering
 *                  TRUE  : Process only SMS from allowed numbers
 *                  FALSE : Process SMS from any number
 *
 * RETURNS
 *  TRUE  : Operation completed successfully
 *          Check pSmsData->isValid to verify extracted data quality:
 *            - TRUE: Complete and valid SMS data extracted
 *            - FALSE: Partial data (in case of incomplete concatenated SMS)
 *  FALSE : Critical failure in SMS reading or processing
 *          Possible reasons:
 *            - Invalid storage index
 *            - Memory allocation failure
 *            - SMS is not a new delivered message
 *            - SMS from unauthorized number (when filtering enabled)
 *            - Incomplete concatenated SMS segments
 *
 * NOTES
 *  - Number filtering provides immediate exit for unauthorized senders
 *  - Concatenated SMS requires all segments for complete message assembly
 *  - Function allocates dynamic memory internally; proper cleanup is handled
 *  - Debug information is logged via APP_DEBUG for troubleshooting
 ******************************************************************************/
bool GetSMSDetails(u32 nIndex, SmsData *pSmsData, bool filterNumbers)
{
    s32 iResult = 0;
    u32 uMsgRef = 0;
    ST_RIL_SMS_TextInfo *pTextInfo = NULL;
    ST_RIL_SMS_DeliverParam *pDeliverTextInfo = NULL;
    char aPhNum[RIL_SMS_PHONE_NUMBER_MAX_LEN] = {0,};
    const char aReplyCon[] = {"Module has received SMS."};
    bool bResult = FALSE;

    // Initialize output structure with default values
    if (pSmsData != NULL) {
        Ql_memset(pSmsData, 0, sizeof(SmsData));
        pSmsData->isValid = false;
    }

    // Allocate memory for SMS text information structure
    pTextInfo = Ql_MEM_Alloc(sizeof(ST_RIL_SMS_TextInfo));
    if (NULL == pTextInfo)
    {
        APP_DEBUG("%s/%d:Ql_MEM_Alloc FAIL! size:%u\r\n", __func__, __LINE__, sizeof(ST_RIL_SMS_TextInfo));
        return false;
    }

    // Read SMS text content using GSM character set
    Ql_memset(pTextInfo, 0x00, sizeof(ST_RIL_SMS_TextInfo));
    iResult = RIL_SMS_ReadSMS_Text(nIndex, LIB_SMS_CHARSET_GSM, pTextInfo);
    if (iResult != RIL_AT_SUCCESS)
    {
        Ql_MEM_Free(pTextInfo);
        APP_DEBUG("Fail to read text SMS[%d], cause:%d\r\n", nIndex, iResult);
        return false;
    }

    // Verify this is a new delivered SMS (not sent or draft message)
    if ((LIB_SMS_PDU_TYPE_DELIVER != (pTextInfo->type)) || (RIL_SMS_STATUS_TYPE_INVALID == (pTextInfo->status)))
    {
        Ql_MEM_Free(pTextInfo);
        APP_DEBUG("WARNING: NOT a new received SMS.\r\n");
        return false;
    }

    // Extract deliver parameters from SMS structure
    pDeliverTextInfo = &((pTextInfo->param).deliverParam);

    // FAST EXIT: Immediately reject unauthorized numbers when filtering is enabled
    // This optimization prevents unnecessary processing of unwanted SMS
    if (filterNumbers && !IsNumberAllowed(pDeliverTextInfo->oa)
        && Ql_strncmp(pDeliverTextInfo->data, device_config.second_password, Ql_strlen(device_config.second_password))
        && Ql_strncmp(pDeliverTextInfo->data, second_password_unicode, Ql_strlen(second_password_unicode)))
    {
        APP_DEBUG("BLOCKED: SMS from unauthorized number: %s\r\n", pDeliverTextInfo->oa);
        Ql_MEM_Free(pTextInfo);
        return false;
    }

    // Handle concatenated SMS (multi-part messages)
    if(TRUE == pDeliverTextInfo->conPres)  //Receive CON-SMS segment
    {
        s8 iBufIdx = 0;
        u8 uSeg = 0;
        u16 uConLen = 0;
        char combinedMessage[RIL_SMS_TEXT_DATA_MAX_LEN] = {0};

        // Find buffer index for this concatenated SMS sequence
        iBufIdx = ConSMSBuf_GetIndex(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,&(pDeliverTextInfo->con));
        if(-1 == iBufIdx)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_GetIndex FAIL! Show this CON-SMS-SEG directly!\r\n");

            // Fill output structure with available segment data (incomplete message)
            if (pSmsData != NULL) {
                Ql_strcpy(pSmsData->message, pDeliverTextInfo->data);
                Ql_strcpy(pSmsData->senderNumber, pDeliverTextInfo->oa);
                Ql_strcpy(pSmsData->dateTime, pDeliverTextInfo->scts);
                pSmsData->isValid = true;
            }

            // Log detailed SMS segment information for debugging
            APP_DEBUG(
                "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u,cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                    (pTextInfo->status),
                    (pTextInfo->type),
                    (pDeliverTextInfo->alpha),
                    (pTextInfo->sca),
                    (pDeliverTextInfo->oa),
                    (pDeliverTextInfo->scts),
                    (pDeliverTextInfo->length),
                    pDeliverTextInfo->con.msgType,
                    pDeliverTextInfo->con.msgRef,
                    pDeliverTextInfo->con.msgTot,
                    pDeliverTextInfo->con.msgSeg
            );
            APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

            Ql_MEM_Free(pTextInfo);
            return true; // Valid information extracted but message is incomplete
        }

        // Add current segment to concatenated SMS buffer
        bResult = ConSMSBuf_AddSeg(
                    g_asConSMSBuf,
                    CON_SMS_BUF_MAX_CNT,
                    iBufIdx,
                    &(pDeliverTextInfo->con),
                    (pDeliverTextInfo->data),
                    (pDeliverTextInfo->length)
        );
        if(FALSE == bResult)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_AddSeg FAIL! Show this CON-SMS-SEG directly!\r\n");

            // Store available segment data in output structure
            if (pSmsData != NULL) {
                Ql_strcpy(pSmsData->message, pDeliverTextInfo->data);
                Ql_strcpy(pSmsData->senderNumber, pDeliverTextInfo->oa);
                Ql_strcpy(pSmsData->dateTime, pDeliverTextInfo->scts);
                pSmsData->isValid = true;
            }

            // Log segment details for debugging purposes
            APP_DEBUG(
                "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u,cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                (pTextInfo->status),
                (pTextInfo->type),
                (pDeliverTextInfo->alpha),
                (pTextInfo->sca),
                (pDeliverTextInfo->oa),
                (pDeliverTextInfo->scts),
                (pDeliverTextInfo->length),
                pDeliverTextInfo->con.msgType,
                pDeliverTextInfo->con.msgRef,
                pDeliverTextInfo->con.msgTot,
                pDeliverTextInfo->con.msgSeg
            );
            APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

            Ql_MEM_Free(pTextInfo);
            return true; // Valid segment data available but concatenation failed
        }

        // Check if all segments of concatenated SMS have been received
        bResult = ConSMSBuf_IsIntact(
                    g_asConSMSBuf,
                    CON_SMS_BUF_MAX_CNT,
                    iBufIdx,
                    &(pDeliverTextInfo->con)
        );
        if(FALSE == bResult)
        {
            APP_DEBUG(
                "Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_IsIntact FAIL! Waiting. cp:1,cy:%d,cr:%d,ct:%d,cs:%d\r\n",
                pDeliverTextInfo->con.msgType,
                pDeliverTextInfo->con.msgRef,
                pDeliverTextInfo->con.msgTot,
                pDeliverTextInfo->con.msgSeg
            );

            Ql_MEM_Free(pTextInfo);
            return false; // Concatenated SMS is incomplete, waiting for more segments
        }

        // Combine all segments into complete message
        uConLen = 0;
        for(uSeg = 1; uSeg <= pDeliverTextInfo->con.msgTot; uSeg++)
        {
            Ql_strcat(combinedMessage, g_asConSMSBuf[iBufIdx].asSeg[uSeg-1].aData);
            uConLen += g_asConSMSBuf[iBufIdx].asSeg[uSeg-1].uLen;
        }

        // Store complete concatenated message in output structure
        if (pSmsData != NULL) {
            Ql_strcpy(pSmsData->message, combinedMessage);
            Ql_strcpy(pSmsData->senderNumber, pDeliverTextInfo->oa);
            Ql_strcpy(pSmsData->dateTime, pDeliverTextInfo->scts);
            pSmsData->isValid = true;
        }

        // Log successful concatenated SMS reassembly
        APP_DEBUG(
            "status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u",
            (pTextInfo->status),
            (pTextInfo->type),
            (pDeliverTextInfo->alpha),
            (pTextInfo->sca),
            (pDeliverTextInfo->oa),
            (pDeliverTextInfo->scts),
            uConLen
        );
        APP_DEBUG("\r\n"); //Print CR LF
        APP_DEBUG("data = %s\r\n", combinedMessage);

        // Reset concatenated SMS context for future messages
        bResult = ConSMSBuf_ResetCtx(g_asConSMSBuf,CON_SMS_BUF_MAX_CNT,iBufIdx);
        if(FALSE == bResult)
        {
            APP_DEBUG("Enter Hdlr_RecvNewSMS,WARNING! ConSMSBuf_ResetCtx FAIL! iBufIdx:%d\r\n",iBufIdx);
        }

        Ql_MEM_Free(pTextInfo);
        return true; // Operation completed successfully
    }

    // Handle regular single-part SMS message
    // Store extracted data in output structure
    if (pSmsData != NULL) {
        Ql_strcpy(pSmsData->message, pDeliverTextInfo->data);
        Ql_strcpy(pSmsData->senderNumber, pDeliverTextInfo->oa);
        Ql_strcpy(pSmsData->dateTime, pDeliverTextInfo->scts);
        pSmsData->isValid = true;
    }

    // Log successful SMS extraction details
    APP_DEBUG("<-- RIL_SMS_ReadSMS_Text OK. eCharSet:LIB_SMS_CHARSET_GSM,nIndex:%u -->\r\n",nIndex);
    APP_DEBUG("status:%u,type:%u,alpha:%u,sca:%s,oa:%s,scts:%s,data length:%u\r\n",
        pTextInfo->status,
        pTextInfo->type,
        pDeliverTextInfo->alpha,
        pTextInfo->sca,
        pDeliverTextInfo->oa,
        pDeliverTextInfo->scts,
        pDeliverTextInfo->length);
    APP_DEBUG("data = %s\r\n",(pDeliverTextInfo->data));

    // Copy phone number for potential auto-reply functionality
    Ql_strcpy(aPhNum, pDeliverTextInfo->oa);
    Ql_MEM_Free(pTextInfo);

    return true; // Operation completed successfully
}



bool SendSMS_Safe(const char* msg, const char* phone, LanguageSetEnum lang)
{
    // --- Input validation ---
    if (msg == NULL || phone == NULL) {
        APP_DEBUG("[SMS] ERROR: NULL input (msg=%p, phone=%p)\r\n", msg, phone);
        return FALSE;
    }

    if (g_sms_mutex_id == 0) {
        APP_DEBUG("[SMS] ERROR: SMS mutex not initialized\r\n");
        return FALSE;
    }

    // --- Critical: Copy inputs IMMEDIATELY to prevent overwrite ---
    //    This must be done BEFORE taking the mutex, to close the race window.
    char local_msg[CON_SMS_SEG_MAX_BYTE];
    char local_phone[PHONE_NUMBER_LEN];

    Sy_strlcpy(local_msg,   msg,   sizeof(local_msg));     // Ensures '\0' termination
    Sy_strlcpy(local_phone, phone, sizeof(local_phone));

    // --- Enter critical section (radio access) ---
    Ql_OS_TakeMutex(g_sms_mutex_id);
    APP_DEBUG("[SMS] Sending SMS (mutex taken)...\r\n");

    // --- Actual transmission (assumed to be non-reentrant) ---
    bool result = SendSMS(local_msg, local_phone, lang);

    // --- Exit critical section ---
    Ql_OS_GiveMutex(g_sms_mutex_id);
    APP_DEBUG("[SMS] %s SMS operation (mutex released)\r\n",
              result ? " Success:" : "❌ Failed:");

    return result;
}


//-------------------------------------------------------------------------

/**
 * @file sms_queue.c
 * @brief Thread-safe circular buffer for SMS message queuing
 * @note  Designed for Quectel OpenCPU's cooperative RTOS (MC60/M66)
 *        No mutex required since tasks yield cooperatively
 */

// Circular buffer storage for SMS messages
// Size defined by SMS_QUEUE_SIZE (typically 2-4 for MC60 RAM constraints)
static SmsData g_queue[SMS_QUEUE_SIZE];

// Circular buffer control variables (must be volatile for cooperative RTOS)
// - volatile ensures compiler doesn't optimize away memory reads/writes
// - Critical for correctness when multiple tasks access queue
static volatile u8 g_head = 0;   // Insertion index (next write position)
static volatile u8 g_tail = 0;   // Extraction index (next read position)
static volatile u8 g_count = 0;  // Current number of messages in queue

/**
 * @brief Push SMS message to circular buffer
 * @param sms [IN] Pointer to SmsData structure to enqueue
 * @return TRUE on success, FALSE if queue is full or invalid input
 *
 * @threadsafe In cooperative RTOS (no preemption), but NOT in preemptive systems
 * @note  - FIFO ordering guaranteed
 *         - SMS data is copied (not referenced) - safe for stack-allocated SMS
 *         - O(1) constant time operation
 */
bool SmsQueue_Push(const SmsData* sms)
{
    // Input validation and queue full check
    if (!sms || g_count >= SMS_QUEUE_SIZE) {
        return FALSE; // Queue full or invalid pointer
    }

    // Copy SMS data to buffer (prevents pointer/reference issues)
    // Using Ql_memcpy for OpenCPU compatibility (handles unaligned access)
    Ql_memcpy(&g_queue[g_head], sms, sizeof(SmsData));

    // Update circular buffer pointers (modular arithmetic)
    // % SMS_QUEUE_SIZE ensures wrap-around at buffer boundaries
    g_head = (g_head + 1) % SMS_QUEUE_SIZE;
    g_count++;  // Atomic increment (safe in cooperative RTOS)

    return TRUE;
}

/**
 * @brief Pop SMS message from circular buffer
 * @param out [OUT] Pointer to SmsData structure to receive dequeued message
 * @return TRUE on success, FALSE if queue is empty or invalid output pointer
 *
 * @threadsafe In cooperative RTOS environment
 * @note  - Preserves FIFO order
 *         - Caller must provide valid memory for 'out' parameter
 *         - O(1) constant time operation
 */
bool SmsQueue_Pop(SmsData* out)
{
    // Input validation and queue empty check
    if (!out || g_count == 0) {
        return FALSE; // Queue empty or invalid output pointer
    }

    // Copy SMS data from buffer to output structure
    Ql_memcpy(out, &g_queue[g_tail], sizeof(SmsData));

    // Update circular buffer pointers
    g_tail = (g_tail + 1) % SMS_QUEUE_SIZE;
    g_count--;  // Atomic decrement (safe in cooperative RTOS)

    return TRUE;
}

/**
 * @brief Check if SMS queue is empty
 * @return TRUE if queue contains no messages, FALSE otherwise
 * @note  O(1) constant time - uses counter instead of head/tail comparison
 */
bool SmsQueue_IsEmpty(void) {
    return g_count == 0;
}

/**
 * @brief Check if SMS queue is full
 * @return TRUE if queue has reached SMS_QUEUE_SIZE capacity, FALSE otherwise
 * @note  O(1) constant time - uses counter for efficiency
 */
bool SmsQueue_IsFull(void)  {
    return g_count >= SMS_QUEUE_SIZE;
}

/**
 * @brief Get current number of messages in queue
 * @return Current message count (0 to SMS_QUEUE_SIZE)
 * @note  O(1) constant time - direct counter access
 */
u32 SmsQueue_Count(void) {
    return g_count;
}
