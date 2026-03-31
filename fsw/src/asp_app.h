#ifndef _asp_app_h_
#define _asp_app_h_

#include "cfe.h"
#include "cfe_error.h"
#include "cfe_evs.h"
#include "cfe_sb.h"
#include "cfe_es.h"

#include "asp_perfids.h"
#include "default_asp_msgids.h"
#include "asp_table.h"
#include "asp_events.h"
#include "asp_msg.h"

#include <asp.h>

#ifndef ASP_DEFAULT_ENGINE_COUNT
#define ASP_DEFAULT_ENGINE_COUNT 1
#endif
#ifndef ASP_DEFAULT_CODE_BYTE_COUNT
#define ASP_DEFAULT_CODE_BYTE_COUNT 4096
#endif
#ifndef ASP_DEFAULT_DATA_ENTRY_COUNT
#define ASP_DEFAULT_DATA_ENTRY_COUNT 2048
#endif
#ifndef ASP_MAX_ENGINE_MEMORY
#define ASP_MAX_ENGINE_MEMORY \
    ((ASP_DEFAULT_ENGINE_COUNT) * \
     ((ASP_DEFAULT_CODE_BYTE_COUNT) + 16 * (ASP_DEFAULT_DATA_ENTRY_COUNT)))
#endif

#if ASP_MAX_ENGINE_MEMORY <= 0
#error Invalid value for ASP_MAX_ENGINE_MEMORY; must be positive
#endif

#define ASP_MAIN_PIPE_NAME "ASP_MAIN_PIPE"
#ifndef ASP_MAIN_PIPE_DEPTH
#define ASP_MAIN_PIPE_DEPTH 32
#endif
#if ASP_MAIN_PIPE_DEPTH < 1
#error Invalid value for ASP_MAIN_PIPE_DEPTH; must be >= 1
#endif

#define ASP_ENGINE_PIPE_NAME_FMT "ASP_ENGINE%02d_PIPE"
#ifndef ASP_ENGINE_PIPE_DEPTH
#define ASP_ENGINE_PIPE_DEPTH 10
#endif
#if ASP_ENGINE_PIPE_DEPTH < 1
#error Invalid value for ASP_ENGINE_PIPE_DEPTH; must be >= 1
#endif

#ifndef ASP_DEFAULT_ENGINE_POLL_PERIOD_MS
#define ASP_DEFAULT_ENGINE_POLL_PERIOD_MS 100
#endif
#if ASP_DEFAULT_ENGINE_POLL_PERIOD_MS < 0
#error Invalid value for ASP_DEFAULT_ENGINE_POLL_PERIOD_MS; must be non-negative
#endif

/* Define filenames of default data images for tables */
#define ASP_CONFIG_TABLE_FILE "/cf/asp_config.tbl"

/* Engine context. */
typedef struct
{
    uint8 engineIndex;
    bool isWaiting, abortOnTimeout, noTimeout;
    CFE_TIME_SysTime_t wakeupTime, timeoutTime;
    CFE_TIME_SysTime_t defaultPollPeriod, pollPeriod;
    CFE_SB_PipeId_t pipeId;
    AspRunResult runResult;

} ASP_EngineContext_t;

/* Engine data. */
typedef struct
{
    AspEngine engine;
    ASP_EngineContext_t context;

} ASP_EngineData_t;

/* Global data. */
typedef struct
{
    /* Command interface counters. */
    uint8 commandCount;
    uint8 errorCount;

    /* Housekeeping telemetry message. */
    ASP_HkTlm_t hkTlm;

    /* Command pipe. */
    CFE_SB_PipeId_t commandPipe;

    /* Tables. */
    CFE_TBL_Handle_t configTableHandle;

    /* Engines data. */
    uint8 enabledEnginesCount;
    uint32 enginesMask, enabledEnginesMask;
    uint8 engineMemory[ASP_MAX_ENGINE_MEMORY];
    ASP_EngineData_t engineData[ASP_MAX_ENGINES];
    uint8 currentEngineIndex;
    int32 maxInstructionsPerKick, remainingInstructionCount;

} ASP_AppData_t;

/* Application entry point. */
void ASP_AppMain(void);

#endif
