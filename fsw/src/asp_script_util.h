#ifndef _asp_script_util_h_
#define _asp_script_util_h_

#include <asp.h>
#include <cfe.h>

AspRunResult ASP_CheckWaitDone
    (AspEngine *, CFE_TIME_SysTime_t);
AspRunResult ASP_SecondsToSysTime
    (AspDataEntry *s, CFE_TIME_SysTime_t *);
AspRunResult ASP_TupleToSysTime
    (AspEngine *, AspDataEntry *s, CFE_TIME_SysTime_t *);
AspRunResult ASP_SysTimeToSeconds
    (AspEngine *, CFE_TIME_SysTime_t, AspDataEntry **result);
AspRunResult ASP_SysTimeToTuple
    (AspEngine *, CFE_TIME_SysTime_t, AspDataEntry **result);

#endif
