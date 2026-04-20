#include "asp_app.h"
#include "asp_script_api.h"
#include "asp_events.h"
#include <cfe.h>

static AspRunResult PrintToString
    (AspEngine *, AspDataEntry *,
     char *buffer, size_t *bufferSize);

AspRunResult AspFunc_print
    (AspEngine *engine,
     AspDataEntry *values, /* group */
     AspDataEntry *sep,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);

    /* Stringized value(s), separating with the specified separator. */
    char buffer[CFE_MISSION_EVS_MAX_MESSAGE_LENGTH] = "", *bufferPtr = buffer;
    size_t remainingBufferSize = sizeof buffer;
    int32_t argCount = 0;
    AspCount(engine, values, &argCount);
    for (int32_t i = 0; i < argCount && remainingBufferSize > 1; i++)
    {
        if (i != 0)
        {
            /* Copy separator between values. */
            size_t copySize = remainingBufferSize;
            AspRunResult result = PrintToString
                (engine, sep, bufferPtr, &copySize);
            if (result != AspRunResult_OK)
                return result;
            remainingBufferSize -= copySize;
            bufferPtr += copySize;
        }

        AspDataEntry *value = AspElement(engine, values, i);

        /* Copy stringized value. */
        size_t copySize = remainingBufferSize;
        AspRunResult result = PrintToString
            (engine, value, bufferPtr, &copySize);
        if (result != AspRunResult_OK)
            return result;
        remainingBufferSize -= copySize;
        bufferPtr += copySize;
    }

    /* Send the resulting string as an event. */
    CFE_EVS_SendEvent
        (ASP_SCRIPT_PRINT_EID, CFE_EVS_EventType_INFORMATION,
         "Engine #%u: %s", context->engineIndex, buffer);

    return AspRunResult_OK;
}

static AspRunResult PrintToString
    (AspEngine *engine, AspDataEntry *value,
     char *buffer, size_t *bufferSize)
{
    if (*bufferSize == 0)
        return AspRunResult_OK;

    AspDataEntry *valueString = AspToString(engine, value);
    if (valueString == 0)
        return AspRunResult_OutOfDataMemory;

    size_t copySize;
    AspStringValue(engine, valueString, &copySize, 0, 0, 0);
    if (copySize >= *bufferSize)
        copySize = *bufferSize - 1;
    AspStringValue(engine, valueString, 0, buffer, 0, copySize);
    *bufferSize = copySize;

    AspUnref(engine, valueString);
    return AspRunResult_OK;
}
