#include "asp_app.h"
#include "asp_msg.h"
#include "asp_script_api.h"
#include "asp_script_util.h"
#include <cfe.h>
#include <stdio.h>

#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;
    char payload[ASP_MAX_CMD_PAYLOAD_LEN];

} ASP_GenericCmd_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_TelemetryHeader_t tlmHeader;
    char payload[ASP_MAX_TLM_PAYLOAD_LEN];

} ASP_GenericTlm_t;
#pragma pack(pop)

static AspRunResult expect_messages
    (AspEngine *, AspDataEntry *msg_ids);

AspRunResult AspFunc_send_command
    (AspEngine *engine,
     AspDataEntry *msg_id, AspDataEntry *fcn_code,
     AspDataEntry *payload,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    if (!AspIsInteger(msg_id) || !AspIsInteger(fcn_code) ||
        !AspIsString(payload))
        return AspRunResult_UnexpectedType;
    int32_t msgIdValue, fcnCodeValue;
    AspIntegerValue(msg_id, &msgIdValue);
    AspIntegerValue(fcn_code, &fcnCodeValue);

    ASP_GenericCmd_t msg;
    int32_t payloadCount = 0;
    AspCount(engine, payload, &payloadCount);
    size_t payloadSize = (size_t)payloadCount;
    size_t msgSize = sizeof msg.cmdHeader + payloadSize;
    if (msgSize > sizeof msg)
        return AspRunResult_Application;

    CFE_Status_t status = CFE_SUCCESS;

    /* Prepare the message. */
    status = CFE_MSG_Init
        (&msg.cmdHeader.Msg,
         CFE_SB_ValueToMsgId((CFE_SB_MsgId_Atom_t)msgIdValue),
         msgSize);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error initializing command message in engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }
    status = CFE_MSG_SetFcnCode
        (&msg.cmdHeader.Msg,
         (CFE_MSG_FcnCode_t)fcnCodeValue);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error setting command function code in engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }
    AspStringValue(engine, payload, 0, msg.payload, 0, payloadSize);

    /* Send the message. */
    status = CFE_SB_TransmitMsg(&msg.cmdHeader.Msg, true);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error transmitting command message from engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_send_telemetry
    (AspEngine *engine,
     AspDataEntry *msg_id,
     AspDataEntry *payload,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    if (!AspIsInteger(msg_id) || !AspIsString(payload))
        return AspRunResult_UnexpectedType;
    int32_t msgIdValue;
    AspIntegerValue(msg_id, &msgIdValue);

    ASP_GenericTlm_t msg;
    int32_t payloadCount = 0;
    AspCount(engine, payload, &payloadCount);
    size_t payloadSize = (size_t)payloadCount;
    size_t msgSize = sizeof msg.tlmHeader + payloadSize;
    if (msgSize > sizeof msg)
        return AspRunResult_Application;

    CFE_Status_t status = CFE_SUCCESS;

    /* Prepare the message. */
    status = CFE_MSG_Init
        (&msg.tlmHeader.Msg,
         CFE_SB_ValueToMsgId((CFE_SB_MsgId_Atom_t)msgIdValue),
         msgSize);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error initializing telemetry message in engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }
    AspStringValue(engine, payload, 0, msg.payload, 0, payloadSize);

    /* Send the message. */
    status = CFE_SB_TransmitMsg(&msg.tlmHeader.Msg, true);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error transmitting telemetry message from engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_expect_messages
    (AspEngine *engine,
     AspDataEntry *msg_ids, /* group */
     AspDataEntry **returnValue)
{
    return expect_messages(engine, msg_ids);
}

static AspRunResult expect_messages
    (AspEngine *engine, AspDataEntry *msg_ids)
{
    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    CFE_Status_t status = CFE_SUCCESS;

    /* Create pipe if necessary. */
    int32_t msgIdCount = 0;
    AspCount(engine, msg_ids, &msgIdCount);
    if (msgIdCount != 0 && context->pipeId == CFE_SB_INVALID_PIPE)
    {
        char pipeName[OS_MAX_API_NAME];
        snprintf
            (pipeName, sizeof pipeName,
             ASP_ENGINE_PIPE_NAME_FMT, context->engineIndex);
        status = CFE_SB_CreatePipe
            (&context->pipeId, ASP_ENGINE_PIPE_DEPTH, pipeName);
        if (status != CFE_SUCCESS)
        {
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error creating pipe for engine #%u, 0x%08lX",
                 context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
        }
    }

    /* Subscribe to each requested message ID. */
    for (int32_t i = 0; i < msgIdCount; i++)
    {
        AspDataEntry *msg_id = AspElement(engine, msg_ids, i);

        if (!AspIsInteger(msg_id))
            return AspRunResult_UnexpectedType;
        int32_t msgIdValue;
        AspIntegerValue(msg_id, &msgIdValue);

        status = CFE_SB_Subscribe
            (CFE_SB_MSGID_C(msgIdValue), context->pipeId);
        if (status != CFE_SUCCESS)
        {
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error subscribing to message ID %d in engine #%u, 0x%08lX",
                 msgIdValue, context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
        }
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_receive_message
    (AspEngine *engine,
     AspDataEntry *msg_ids, /* group */
     AspDataEntry *timeout,
     AspDataEntry *poll_period,
     AspDataEntry *expect_more,
     AspDataEntry **returnValue)
{
    CFE_TIME_SysTime_t nowSysTime = CFE_TIME_GetTime();

    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    CFE_Status_t status = CFE_SUCCESS;
    AspRunResult result = AspRunResult_OK;

    if (!AspAgain(engine))
    {
        if (!AspIsBoolean(expect_more))
            return AspRunResult_UnexpectedType;

        /* Determine the timeout time. */
        context->noTimeout = AspIsNone(timeout);
        if (!context->noTimeout)
        {
            CFE_TIME_SysTime_t timeoutDuration;
            result = ASP_SecondsToSysTime
                (timeout, &timeoutDuration);
            if (result != AspRunResult_OK)
                return result;
            context->timeoutTime = CFE_TIME_Add
                (nowSysTime, timeoutDuration);
        }

        /* Determine the message polling period. */
        if (AspIsNone(poll_period))
            context->pollPeriod = context->defaultPollPeriod;
        else
        {
            result = ASP_SecondsToSysTime
                (poll_period, &context->pollPeriod);
            if (result != AspRunResult_OK)
                return result;
        }

        /* Subscribe to any requested message IDs. */
        AspRunResult expectResult = expect_messages(engine, msg_ids);
        if (expectResult != AspRunResult_OK)
            return expectResult;
    }

    /* Check if a message has arrived. */
    CFE_SB_Buffer_t *messageBuffer;
    status = CFE_SB_ReceiveBuffer
        (&messageBuffer, context->pipeId, CFE_SB_POLL);
    switch (status)
    {
        case CFE_SUCCESS:
            break;

        case CFE_SB_NO_MESSAGE:
        {
            /* Check for timeout if applicable. */
            if (!context->noTimeout)
            {
                CFE_TIME_Compare_t compareResult = CFE_TIME_Compare
                    (nowSysTime, context->timeoutTime);
                if (compareResult == CFE_TIME_A_GT_B)
                {
                    if (context->abortOnTimeout)
                        return AspRunResult_Application;
                    else
                    {
                        /* Indicate timeout in return value. */
                        *returnValue = AspNewTuple(engine);
                        AspDataEntry *msgType = AspNewNone(engine);
                        AspDataEntry *msgId = AspNewNone(engine);
                        AspDataEntry *fcnCode = AspNewNone(engine);
                        AspDataEntry *data = AspNewNone(engine);
                        if (*returnValue == 0 ||
                            msgType == 0 || msgId == 0 || fcnCode == 0 ||
                            !AspTupleAppend
                                (engine, *returnValue, msgType, true) ||
                            !AspTupleAppend
                                (engine, *returnValue, msgId, true) ||
                            !AspTupleAppend
                                (engine, *returnValue, fcnCode, true) ||
                            !AspTupleAppend
                                (engine, *returnValue, data, true))
                            return AspRunResult_OutOfDataMemory;

                        return AspRunResult_OK;
                    }
                }
            }

            /* Determine the next time to check for a message. */
            context->isWaiting =
                context->pollPeriod.Seconds != 0 ||
                context->pollPeriod.Subseconds != 0;
            if (context->isWaiting)
                context->wakeupTime = CFE_TIME_Add
                    (nowSysTime, context->pollPeriod);

            return AspRunResult_Again;
        }

        default:
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error retrieving to messages in engine #%u, 0x%08lX",
                 context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
    }

    /* Get the message type. */
    CFE_MSG_Type_t msgTypeValue;
    status = CFE_MSG_GetType(&messageBuffer->Msg, &msgTypeValue);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error determining received message type"
             " in engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }

    /* Get the message ID. */
    CFE_SB_MsgId_t msgIdValue;
    status = CFE_MSG_GetMsgId(&messageBuffer->Msg, &msgIdValue);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
             "Error determining received message ID"
             " in engine #%u, 0x%08lX",
             context->engineIndex, (unsigned long)status);
        return AspRunResult_Application;
    }

    /* Get the function code for a command message. */
    CFE_MSG_FcnCode_t fcnCodeValue = 0;
    if (msgTypeValue == CFE_MSG_Type_Cmd)
    {
        status = CFE_MSG_GetFcnCode(&messageBuffer->Msg, &fcnCodeValue);
        if (status != CFE_SUCCESS)
        {
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error determining received message function code"
                 " in engine #%u, 0x%08lX",
                 context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
        }
    }

    /* Extract the message data into a string. */
    AspDataEntry *data = AspNewString
        (engine,
         (const char *)CFE_SB_GetUserData(&messageBuffer->Msg),
         CFE_SB_GetUserDataLength(&messageBuffer->Msg));
    if (data == 0)
        return AspRunResult_OutOfDataMemory;

    /* Prepare the return value with the components of the message. */
    *returnValue = AspNewTuple(engine);
    AspDataEntry *msgType = AspNewInteger
        (engine, msgTypeValue == CFE_MSG_Type_Cmd ? 0 : 1);
    AspDataEntry *msgId = AspNewInteger
        (engine, (int32_t)CFE_SB_MsgIdToValue(msgIdValue));
    AspDataEntry *fcnCode = AspNewInteger
        (engine, (int32_t)fcnCodeValue);
    if (*returnValue == 0 ||
        msgType == 0 || msgId == 0 || fcnCode == 0 ||
        !AspTupleAppend(engine, *returnValue, msgType, true) ||
        !AspTupleAppend(engine, *returnValue, msgId, true) ||
        !AspTupleAppend(engine, *returnValue, fcnCode, true) ||
        !AspTupleAppend(engine, *returnValue, data, true))
        return AspRunResult_OutOfDataMemory;

    /* If applicable, delete the pipe, along with all its message
       subscriptions. */
    if (!AspIsTrue(engine, expect_more))
    {
        status = CFE_SB_DeletePipe(context->pipeId);
        if (status != CFE_SUCCESS)
        {
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error deleting pipe for engine #%u, 0x%08lX",
                 context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
        }
        context->noTimeout = true;
        context->pipeId = CFE_SB_INVALID_PIPE;
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_cancel_receive_message
    (AspEngine *engine,
     AspDataEntry **returnValue)
{
    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    CFE_Status_t status = CFE_SUCCESS;

    if (context->pipeId != CFE_SB_INVALID_PIPE)
    {
        /* Delete the pipe, along with all its message subscriptions. */
        status = CFE_SB_DeletePipe(context->pipeId);
        if (status != CFE_SUCCESS)
        {
            CFE_EVS_SendEvent
                (ASP_SCRIPT_ERROR_EID, CFE_EVS_EventType_ERROR,
                 "Error deleting pipe for engine #%u, 0x%08lX",
                 context->engineIndex, (unsigned long)status);
            return AspRunResult_Application;
        }
        context->pipeId = CFE_SB_INVALID_PIPE;
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_get_receive_timeout_abort
    (AspEngine *engine,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    /* Return the current value. */
    *returnValue = AspNewBoolean(engine, context->abortOnTimeout);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_set_receive_timeout_abort
    (AspEngine *engine,
     AspDataEntry *enable,
     AspDataEntry **returnValue)
{
    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    /* Return the old value. */
    *returnValue = AspNewBoolean(engine, context->abortOnTimeout);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    /* Update the value. */
    context->abortOnTimeout = AspIsTrue(engine, enable);

    return AspRunResult_OK;
}

AspRunResult AspFunc_get_default_poll_period
    (AspEngine *engine,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    /* Return the current value. */
    return ASP_SysTimeToSeconds
        (engine, context->pollPeriod, returnValue);
}

AspRunResult AspFunc_set_default_poll_period
    (AspEngine *engine,
     AspDataEntry *s,
     AspDataEntry **returnValue)
{
    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    AspRunResult result = AspRunResult_OK;

    /* Return the old value. */
    result = ASP_SysTimeToSeconds
        (engine, context->pollPeriod, returnValue);
    if (result != AspRunResult_OK)
        return result;

    /* Update the value. */
    return ASP_SecondsToSysTime(s, &context->pollPeriod);
}
