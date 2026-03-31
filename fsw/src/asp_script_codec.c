#include "asp_script_api.h"
#include <stdint.h>

static AspRunResult CheckDecodeArguments
    (AspEngine *, AspDataEntry *str, AspDataEntry *offset, unsigned fieldSize,
     uint32_t *offsetValue);

AspRunResult AspFunc_encode_i8
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsInteger(x))
        return AspRunResult_UnexpectedType;

    int32_t sValue;
    AspIntegerValue(x, &sValue);
    if (sValue < INT8_MIN || sValue > INT8_MAX)
        return AspRunResult_ValueOutOfRange;

    uint32_t uValue = *(uint32_t *)&sValue;
    uint8_t byte = uValue & 0xFF;
    *returnValue = AspNewString(engine, (const char *)&byte, 1);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_u8
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsInteger(x))
        return AspRunResult_UnexpectedType;

    int32_t sValue;
    AspIntegerValue(x, &sValue);
    if (sValue < 0 || sValue > UINT8_MAX)
        return AspRunResult_ValueOutOfRange;

    uint32_t uValue = *(uint32_t *)&sValue;
    uint8_t byte = uValue & 0xFF;
    *returnValue = AspNewString(engine, (const char *)&byte, 1);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_i16
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsInteger(x))
        return AspRunResult_UnexpectedType;

    int32_t sValue;
    AspIntegerValue(x, &sValue);
    if (sValue < INT16_MIN || sValue > INT16_MAX)
        return AspRunResult_ValueOutOfRange;

    int16_t i16 = (int16_t)sValue;
    *returnValue = AspNewString(engine, (const char *)&i16, 2);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_u16
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsInteger(x))
        return AspRunResult_UnexpectedType;

    int32_t sValue;
    AspIntegerValue(x, &sValue);
    if (sValue < 0 || sValue > UINT16_MAX)
        return AspRunResult_ValueOutOfRange;

    uint32_t uValue = *(uint32_t *)&sValue;
    uint16_t u16 = (uint16_t)uValue;
    *returnValue = AspNewString(engine, (const char *)&u16, 2);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_i32
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsInteger(x))
        return AspRunResult_UnexpectedType;

    int32_t value;
    AspIntegerValue(x, &value);
    *returnValue = AspNewString(engine, (const char *)&value, 4);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_f32
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsFloat(x))
        return AspRunResult_UnexpectedType;

    double value;
    AspFloatValue(x, &value);
    float f32 = (float)value;
    *returnValue = AspNewString(engine, (const char *)&f32, 4);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_f64
    (AspEngine *engine, AspDataEntry *x, AspDataEntry **returnValue)
{
    if (!AspIsFloat(x))
        return AspRunResult_UnexpectedType;

    double value;
    AspFloatValue(x, &value);
    *returnValue = AspNewString(engine, (const char *)&value, 8);

    return AspRunResult_OK;
}

AspRunResult AspFunc_encode_str
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *len, AspDataEntry *fill,
     AspDataEntry **returnValue)
{
    if (!AspIsString(str) || !AspIsInteger(len) || !AspIsString(fill))
        return AspRunResult_UnexpectedType;
    int32_t fillLen = 0;
    AspCount(engine, fill, &fillLen);
    if (fillLen != 1)
        return AspRunResult_ValueOutOfRange;
    int32_t lenValue;
    AspIntegerValue(len, &lenValue);
    if (lenValue < 0)
        return AspRunResult_ValueOutOfRange;
    char fillChar = AspStringElement(engine, fill, 0);

    int32_t strLen = 0;
    AspCount(engine, str, &strLen);
    *returnValue = AspNewString(engine, 0, 0);
    for (int32_t i = 0; i < lenValue; i++)
    {
        char c = i < strLen ?
            AspStringElement(engine, str, i) : fillChar;
        bool appendResult = AspStringAppend
            (engine, *returnValue, &c, 1);
        if (!appendResult)
            return AspRunResult_OutOfDataMemory;
    }

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_i8
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 1, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char c;
    AspStringValue(engine, str, 0, &c, offsetValue, 1);
    int32_t resultValue = (int32_t)*(int8_t *)&c;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_u8
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 1, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char c;
    AspStringValue(engine, str, 0, &c, offsetValue, 1);
    int32_t resultValue = (int32_t)*(uint8_t *)&c;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_i16
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 2, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char buffer[2];
    AspStringValue(engine, str, 0, buffer, offsetValue, 2);
    int32_t resultValue = (int32_t)*(int16_t *)buffer;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_u16
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 2, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char buffer[2];
    AspStringValue(engine, str, 0, buffer, offsetValue, 2);
    int32_t resultValue = (int32_t)*(uint16_t *)buffer;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_i32
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 4, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char buffer[4];
    AspStringValue(engine, str, 0, buffer, offsetValue, 4);
    int32_t resultValue = *(int32_t *)buffer;

    *returnValue = AspNewInteger(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_f32
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 4, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char buffer[4];
    AspStringValue(engine, str, 0, buffer, offsetValue, 4);
    double resultValue = (double)*(float *)buffer;

    *returnValue = AspNewFloat(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_f64
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, 8, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    char buffer[8];
    AspStringValue(engine, str, 0, buffer, offsetValue, 8);
    double resultValue = *(double *)buffer;

    *returnValue = AspNewFloat(engine, resultValue);
    if (*returnValue == 0)
        return AspRunResult_OutOfDataMemory;

    return AspRunResult_OK;
}

AspRunResult AspFunc_decode_str
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *len, AspDataEntry *offset,
     AspDataEntry **returnValue)
{
    if (!AspIsInteger(len))
        return AspRunResult_UnexpectedType;
    int32_t signedLenValue;
    AspIntegerValue(len, &signedLenValue);
    if (signedLenValue < 0)
        return AspRunResult_ValueOutOfRange;
    uint32_t lenValue = (uint32_t)signedLenValue;
    uint32_t offsetValue;
    AspRunResult checkResult = CheckDecodeArguments
        (engine, str, offset, (unsigned)lenValue, &offsetValue);
    if (checkResult != AspRunResult_OK)
        return checkResult;

    *returnValue = AspNewString(engine, 0, 0);
    for (unsigned i = 0; i < lenValue; i++)
    {
        char c = AspStringElement(engine, str, (int32_t)(offsetValue + i));
        if (c == '\0')
            break;
        bool appendResult = AspStringAppend
            (engine, *returnValue, &c, 1);
        if (!appendResult)
            return AspRunResult_OutOfDataMemory;
    }

    return AspRunResult_OK;
}

static AspRunResult CheckDecodeArguments
    (AspEngine *engine,
     AspDataEntry *str, AspDataEntry *offset, unsigned fieldSize,
     uint32_t *offsetValue)
{
    if (!AspIsString(str) || !AspIsInteger(offset))
        return AspRunResult_UnexpectedType;
    int32_t signedOffsetValue;
    AspIntegerValue(offset, &signedOffsetValue);
    if (signedOffsetValue < 0)
        return AspRunResult_ValueOutOfRange;
    *offsetValue = (uint32_t)signedOffsetValue;
    int32_t strLen = 0;
    AspCount(engine, str, &strLen);
    if ((uint32_t)strLen < *offsetValue + fieldSize)
        return AspRunResult_ValueOutOfRange;

    return AspRunResult_OK;
}
