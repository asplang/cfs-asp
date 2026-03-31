#include "asp_app.h"
#include "asp_script_api.h"
#include "asp_script_util.h"
#include <cfe.h>

AspRunResult AspFunc_get_time
    (AspEngine *engine, AspDataEntry **returnValue)
{
    return ASP_SysTimeToTuple(engine, CFE_TIME_GetTime(), returnValue);
}

AspRunResult AspFunc_add_time
    (AspEngine *engine,
     AspDataEntry *t, AspDataEntry *s,
     AspDataEntry **returnValue)
{
    AspRunResult result = AspRunResult_OK;

    CFE_TIME_SysTime_t baseSysTime, durationSysTime;
    result = ASP_TupleToSysTime(engine, t, &baseSysTime);
    if (result != AspRunResult_OK)
        return result;
    result = ASP_SecondsToSysTime(s, &durationSysTime);
    if (result != AspRunResult_OK)
        return result;

    CFE_TIME_SysTime_t resultSysTime = CFE_TIME_Add
        (baseSysTime, durationSysTime);

    return ASP_SysTimeToTuple(engine, resultSysTime, returnValue);
}

AspRunResult AspFunc_time_diff
    (AspEngine *engine, AspDataEntry *t1, AspDataEntry *t2,
     AspDataEntry **returnValue)
{
    AspRunResult result = AspRunResult_OK;

    CFE_TIME_SysTime_t sysTime1, sysTime2;
    result = ASP_TupleToSysTime(engine, t1, &sysTime1);
    if (result != AspRunResult_OK)
        return result;
    result = ASP_TupleToSysTime(engine, t2, &sysTime2);
    if (result != AspRunResult_OK)
        return result;

    CFE_TIME_SysTime_t resultSysTime = CFE_TIME_Subtract
        (sysTime1, sysTime2);

    return ASP_SysTimeToSeconds(engine, resultSysTime, returnValue);
}

AspRunResult AspFunc_compare_times
    (AspEngine *engine, AspDataEntry *t1, AspDataEntry *t2,
     AspDataEntry **returnValue)
{
    AspRunResult result = AspRunResult_OK;

    CFE_TIME_SysTime_t sysTime1, sysTime2;
    result = ASP_TupleToSysTime(engine, t1, &sysTime1);
    if (result != AspRunResult_OK)
        return result;
    result = ASP_TupleToSysTime(engine, t2, &sysTime2);
    if (result != AspRunResult_OK)
        return result;

    CFE_TIME_Compare_t compareResult = CFE_TIME_Compare
        (sysTime1, sysTime2);
    int32_t resultValue =
        compareResult == CFE_TIME_A_LT_B ? -1 :
        compareResult == CFE_TIME_A_GT_B ? 1 : 0;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_sleep
    (AspEngine *engine, AspDataEntry *s, AspDataEntry **returnValue)
{
    CFE_TIME_SysTime_t nowSysTime = CFE_TIME_GetTime();

    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    if (!AspAgain(engine))
    {
        /* First time through, calculate the wake-up time. */
        CFE_TIME_SysTime_t durationSysTime;
        AspRunResult conversionResult = ASP_SecondsToSysTime
            (s, &durationSysTime);
        if (conversionResult != AspRunResult_OK)
            return conversionResult;
        context->isWaiting = true;
        context->wakeupTime = CFE_TIME_Add(nowSysTime, durationSysTime);
    }

    return ASP_CheckWaitDone(engine, nowSysTime);
}

AspRunResult AspFunc_sleep_until
    (AspEngine *engine, AspDataEntry *t, AspDataEntry **returnValue)
{
    CFE_TIME_SysTime_t nowSysTime = CFE_TIME_GetTime();

    AspRunResult result = AspRunResult_OK;

    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    if (!AspAgain(engine))
    {
        /* First time through, store the wake-up time. */
        CFE_TIME_SysTime_t sysTime;
        result = ASP_TupleToSysTime(engine, t, &sysTime);
        if (result != AspRunResult_OK)
            return result;

        context->isWaiting = true;
        context->wakeupTime = sysTime;
    }

    return ASP_CheckWaitDone(engine, nowSysTime);
}
