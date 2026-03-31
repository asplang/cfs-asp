#include "asp_script_util.h"
#include "asp_app.h"
#include <cfe.h>
#include <math.h>

AspRunResult ASP_CheckWaitDone
    (AspEngine *engine, CFE_TIME_SysTime_t sysTime)
{
    ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    /* Check if the wait is over. */
    CFE_TIME_Compare_t compareResult = CFE_TIME_Compare
        (sysTime, context->wakeupTime);
    if (compareResult == CFE_TIME_A_LT_B)
        return AspRunResult_Again;

    /* We're done waiting. */
    context->isWaiting = false;
    return AspRunResult_OK;
}

AspRunResult ASP_SecondsToSysTime
    (AspDataEntry *s, CFE_TIME_SysTime_t *sysTime)
{
    if (AspIsInteger(s))
    {
        int32_t secValue;
        AspIntegerValue(s, &secValue);
        if (secValue < 0)
            return AspRunResult_ValueOutOfRange;
        sysTime->Seconds = *(uint32 *)&secValue;
        sysTime->Subseconds = 0;
    }
    else
    {
        double secValue;
        if (!AspFloatValue(s, &secValue))
            return AspRunResult_UnexpectedType;
        if (secValue < 0)
            return AspRunResult_ValueOutOfRange;
        double wholeSecs;
        double fractionOfSec = modf(secValue, &wholeSecs);
        uint32 microSecs = (uint32)(1e6 * fractionOfSec);
        if (microSecs > 999999)
            microSecs = 999999;
        sysTime->Seconds = (uint32)wholeSecs;
        sysTime->Subseconds = CFE_TIME_Micro2SubSecs(microSecs);
    }

    return AspRunResult_OK;
}

AspRunResult ASP_TupleToSysTime
    (AspEngine *engine, AspDataEntry *tuple, CFE_TIME_SysTime_t *sysTime)
{
    if (!AspIsTuple(tuple))
        return AspRunResult_UnexpectedType;
    int32_t tupleCount = 0;
    AspCount(engine, tuple, &tupleCount);
    if (tupleCount != 2)
        return AspRunResult_UnexpectedType;
    int32_t secValue, subSecValue;
    if (!AspIntegerValue(AspElement(engine, tuple, 0), &secValue) ||
        !AspIntegerValue(AspElement(engine, tuple, 1), &subSecValue))
        return AspRunResult_UnexpectedType;

    sysTime->Seconds = *(uint32 *)&secValue;
    sysTime->Subseconds = *(uint32 *)&subSecValue;

    return AspRunResult_OK;
}

AspRunResult ASP_SysTimeToSeconds
    (AspEngine *engine, CFE_TIME_SysTime_t sysTime, AspDataEntry **result)
{
    if (sysTime.Subseconds == 0)
    {
        *result = AspNewInteger
            (engine, (int32_t)*(int32 *)&sysTime.Seconds);
    }
    else
    {
        double seconds = (double)*(int32 *)&sysTime.Seconds;
        uint32 microseconds = CFE_TIME_Sub2MicroSecs(sysTime.Subseconds);
        *result = AspNewFloat
            (engine, seconds + 1e-6 * *(int32 *)&microseconds);
    }
    if (*result == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult ASP_SysTimeToTuple
    (AspEngine *engine, CFE_TIME_SysTime_t sysTime, AspDataEntry **result)
{
    *result = AspNewTuple(engine);
    AspDataEntry *seconds = AspNewInteger
        (engine, *(int32_t *)&sysTime.Seconds);
    AspDataEntry *subseconds = AspNewInteger
        (engine, *(int32_t *)&sysTime.Subseconds);
    if (*result == 0 || seconds == 0 || subseconds == 0 ||
        !AspTupleAppend(engine, *result, seconds, true) ||
        !AspTupleAppend(engine, *result, subseconds, true))
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}
