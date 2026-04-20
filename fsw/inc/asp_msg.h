#ifndef _asp_msg_h_
#define _asp_msg_h_

#include "cfe_msg.h"
#include "asp_table.h"

/* Asp command codes. */
#define ASP_NOOP_CC 0
#define ASP_RESET_COUNTERS_CC 1
#define ASP_RESET_ALL_ENGINES_CC 2
#define ASP_KICK_CC 10
#define ASP_STEP_LIMIT_CC 12
#define ASP_START_SCRIPT_CC 20
#define ASP_STOP_SCRIPTS_CC 21
#define ASP_ENABLE_ENGINES_CC 30
#define ASP_DISABLE_ENGINES_CC 31

#ifndef ASP_MAX_PATH_LEN
#define ASP_MAX_PATH_LEN 128
#endif
#ifndef ASP_MAX_ARGS_LEN
#define ASP_MAX_ARGS_LEN 128
#endif
#ifndef ASP_MAX_PROGRESS_MSG_LEN
#define ASP_MAX_PROGRESS_MSG_LEN 128
#endif
#ifndef ASP_MAX_CMD_PAYLOAD_LEN
#define ASP_MAX_CMD_PAYLOAD_LEN 1024
#endif
#ifndef ASP_MAX_TLM_PAYLOAD_LEN
#define ASP_MAX_TLM_PAYLOAD_LEN 2048
#endif

/* Type definition for generic "no arguments" command. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

} ASP_NoArgsCmd_t;
#pragma pack(pop)

typedef ASP_NoArgsCmd_t ASP_NoopCmd_t;

typedef ASP_NoArgsCmd_t ASP_ResetCountersCmd_t;

typedef ASP_NoArgsCmd_t ASP_ResetAllEnginesCmd_t;

/* ASP_KickCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Mask of engines to kick. LSb is for engine #0, etc. */
    uint32 enginesMask;
} ASP_KickCmd_t;
#pragma pack(pop)

/* ASP_StepLimitCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Mask of engines to apply this seting to. LSb is for engine #0, etc. */
    uint32 enginesMask;

    /* Custom step limiting. */
    uint8 useCustomStepLimit; /* 0 = use default; 1 = use customStepLimit */
    uint32 customStepLimit;

} ASP_StepLimitCmd_t;
#pragma pack(pop)

/* ASP_StartScriptCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Engine index, between 0 and ASP_MAX_ENGINES - 1. The engine must also
       be configured via the config table. */
    uint8 engineIndex;

    /* Delayed start specification. */
    uint8 startLater; /* 0 = start now; 1 = start at or after startTime */
    CFE_TIME_SysTime_t startTime; /* ignored if startLater == 0 */

    /* Script file name and optional arguments. */
    char scriptFileName[ASP_MAX_PATH_LEN];
    char arguments[ASP_MAX_ARGS_LEN];

} ASP_StartScriptCmd_t;
#pragma pack(pop)

/* ASP_StopScriptsCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Mask of engines to stop. LSb is for engine #0, etc. */
    uint32 enginesMask;

} ASP_StopScriptsCmd_t;
#pragma pack(pop)

/* ASP_EnableEnginesCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Mask of engines to enable. LSb is for engine #0, etc. */
    uint32 enginesMask;

} ASP_EnableEnginesCmd_t;
#pragma pack(pop)

/* ASP_DisableEnginesCmd_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_CommandHeader_t cmdHeader;

    /* Mask of engines to disable. LSb is for engine #0, etc. */
    uint32 enginesMask;

} ASP_DisableEnginesCmd_t;
#pragma pack(pop)

/* ASP_EngineStatusTlm_t. */
#pragma pack(push, 1)
typedef struct
{
    /* Run and waiting statuses. */
    uint8 isRunning; /* 0 = no script or not configured; 1 = script running */
    uint8 isWaiting; /* 0 = not waiting; 1 = waiting */
    uint8 isWaitingForMessage; /* 0 = not waiting; 1 = waiting */
    uint8 isStalled; /* 0 = not stalled; 1 = stalled due to step limiting */

    /* Script execution progress. */
    uint32 stepCount;

    /* Script result. Normally AspRunResult_OK (0) unless an error has
       occurred. */
    uint16 runResult;
    uint16 spare2;

    /* Engine information. */
    uint32 programCounter;
    uint32 lowFreeDataMemoryCount;

    /* Future time at which the currently running script will wake up and
       continue executing.  Applicable only when isWaiting is 1 (true). */
    CFE_TIME_SysTime_t wakeupTime;

} ASP_EngineStatusTlm_t;
#pragma pack(pop)

/* ASP_HkTlm_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_TelemetryHeader_t tlmHeader;

    /* Command counters. */
    uint16 commandCount;
    uint16 commandErrorCount;
    uint16 kickCount;

    /* Mask of configured and enabled script engines. LSb is for engine #0,
       etc. */
    uint32 configuredEnginesMask;
    uint32 enabledEnginesMask;

    /* Script engine statuses. */
    ASP_EngineStatusTlm_t engineStatuses[ASP_MAX_ENGINES];

} ASP_HkTlm_t;
#pragma pack(pop)

/* ASP_ProgressTlm_t. */
#pragma pack(push, 1)
typedef struct
{
    CFE_MSG_TelemetryHeader_t tlmHeader;

    /* Progress indicators. */
    uint32 stepCount;
    uint32 programCounter;

    /* Engine index. */
    uint8 engineIndex;

    /* Null-terminated progress message provided by the script. */
    char message[ASP_MAX_PROGRESS_MSG_LEN];

} ASP_ProgressTlm_t;
#pragma pack(pop)

#endif
