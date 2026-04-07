#include "asp_events.h"
#include "asp_version.h"
#include "asp_app.h"
#include "asp_table.h"
#include "asp_script_api.h"

#include <cfe.h>
#include <stdlib.h>

static CFE_Status_t AppInit(void);
static CFE_Status_t ValidateConfigTable(void *table);
static CFE_Status_t HandleConfigTableLoad(void);
static void ProcessRequest(const CFE_MSG_Message_t *);
static void ProcessCommand(const CFE_MSG_Message_t *);
static void ProcessNoopCommand(const CFE_MSG_Message_t *);
static void ProcessResetCountersCommand(const CFE_MSG_Message_t *);
static void ProcessResetAllEnginesCommand(const CFE_MSG_Message_t *);
static void ProcessKickCommand(const CFE_MSG_Message_t *);
static void ProcessStartScriptCommand(const CFE_MSG_Message_t *);
static void ProcessStopScriptsCommand(const CFE_MSG_Message_t *);
static void ProcessEnableEnginesCommand(const CFE_MSG_Message_t *);
static void ProcessDisableEnginesCommand(const CFE_MSG_Message_t *);
static bool VerifyCommandLength
    (const CFE_MSG_Message_t *, uint16 expectedLength);
static void ReportHousekeepingTlm(const CFE_MSG_Message_t *);
static int32 StepEngines(void);
static void CloseEngineContext(ASP_EngineContext_t *);
static AspRunResult CFSAspCodePageReader
    (void *id, uint32_t offset, size_t *size, void *codePage);

ASP_AppData_t ASP_AppData;

void ASP_AppMain(void)
{
    CFE_Status_t status = CFE_SUCCESS;
    uint32 runStatus = CFE_ES_RunStatus_APP_RUN;

    CFE_ES_PerfLogEntry(ASP_PERF_ID);

    status = AppInit();
    if (status != CFE_SUCCESS)
        runStatus = CFE_ES_RunStatus_APP_ERROR;

    while (CFE_ES_RunLoop(&runStatus))
    {
        CFE_SB_Buffer_t *messageBuffer;

        /* Advance all engines, determining the least amount of time before any
           script can meaningfully advance again. */
        int32 waitTimeMs = StepEngines();

        /* Wait for the next command message, indicating idle status to
           performance measuring while we wait. */
        int32 timeout =
            waitTimeMs == 0 ? CFE_SB_POLL :
            waitTimeMs == -1 ? CFE_SB_PEND_FOREVER :
            waitTimeMs;
        CFE_ES_PerfLogExit(ASP_PERF_ID);
        status = CFE_SB_ReceiveBuffer
            (&messageBuffer, ASP_AppData.commandPipe, timeout);
        CFE_ES_PerfLogEntry(ASP_PERF_ID);
        if (status == CFE_SUCCESS)
        {
            ProcessRequest(&messageBuffer->Msg);
        }
        else if (status != CFE_SB_TIME_OUT && status != CFE_SB_NO_MESSAGE)
        {
            CFE_EVS_SendEvent
                (ASP_PIPE_ERR_EID, CFE_EVS_EventType_ERROR,
                 "SB pipe read error 0x%X; app will exit",
                 (unsigned)status);
            runStatus = CFE_ES_RunStatus_APP_ERROR;
        }
    }

    CFE_ES_PerfLogExit(ASP_PERF_ID);
    CFE_ES_ExitApp(runStatus);
}

static CFE_Status_t AppInit(void)
{
    CFE_Status_t status = CFE_SUCCESS;

    /* Initialize app command execution counters. */
    ASP_AppData.commandCount = 0;
    ASP_AppData.errorCount = 0;
    ASP_AppData.enginesMask = 0;
    ASP_AppData.enabledEnginesMask = 0;

    /* Register for events. */
    status = CFE_EVS_Register(0, 0, CFE_EVS_NO_FILTER);
    if (status != CFE_SUCCESS)
    {
        CFE_ES_WriteToSysLog
            ("Asp: Error registering events, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Initialize housekeeping message (clear user data area). */
    CFE_MSG_Init
        (&ASP_AppData.hkTlm.tlmHeader.Msg,
         CFE_SB_ValueToMsgId(ASP_HK_TLM_MID),
         sizeof ASP_AppData.hkTlm);

    /* Create software bus message pipe. */
    status = CFE_SB_CreatePipe
        (&ASP_AppData.commandPipe,
         ASP_MAIN_PIPE_DEPTH, ASP_MAIN_PIPE_NAME);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_STARTUP_EID, CFE_EVS_EventType_ERROR,
             "Error creating main pipe, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Subscribe to commands. */
    status = CFE_SB_Subscribe
        (CFE_SB_ValueToMsgId(ASP_CMD_MID),
         ASP_AppData.commandPipe);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_STARTUP_EID, CFE_EVS_EventType_ERROR,
             "Error subscribing to commands, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Subscribe to housekeeping telemetry requests. */
    status = CFE_SB_Subscribe
        (CFE_SB_ValueToMsgId(ASP_SEND_HK_MID),
         ASP_AppData.commandPipe);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_STARTUP_EID, CFE_EVS_EventType_ERROR,
             "Error subscribing to HK request, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Register configuration table. */
    status = CFE_TBL_Register
        (&ASP_AppData.configTableHandle,
         "ConfigTable",
         sizeof(ASP_ConfigTable_t),
         CFE_TBL_OPT_DEFAULT,
         ValidateConfigTable);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_STARTUP_EID, CFE_EVS_EventType_ERROR,
             "Error registering configuration table, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Load configuration table. */
    status = CFE_TBL_Load
        (ASP_AppData.configTableHandle,
         CFE_TBL_SRC_FILE, ASP_CONFIG_TABLE_FILE);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_STARTUP_EID, CFE_EVS_EventType_ERROR,
             "Error loading configuration table, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Initialize according to configuration table. */
    status = HandleConfigTableLoad();
    if (status != CFE_SUCCESS)
        return status;

    /* Report version information. */
    uint8_t aspVersion[4];
    AspEngineVersion(aspVersion);
    CFE_EVS_SendEvent
        (ASP_STARTUP_EID, CFE_EVS_EventType_INFORMATION,
         "ASP App Initialized. Version %d.%d.%d.%d"
         ", Asp version %d.%d.%d.%d",
         ASP_MAJOR_VERSION, ASP_MINOR_VERSION,
         ASP_REVISION, ASP_MISSION_REV,
         aspVersion[0], aspVersion[1], aspVersion[2], aspVersion[3]);

    return CFE_SUCCESS;
}

static CFE_Status_t ValidateConfigTable(void *table)
{
    ASP_ConfigTable_t *configTable = (ASP_ConfigTable_t *)table;

    /* Ensure that no engines are running a script. */
    unsigned runningCount = 0;
    for (unsigned i = 0; i < ASP_MAX_ENGINES; i++)
    {
        if ((ASP_AppData.enginesMask & 1 << i) != 0 &&
            AspIsRunnable(&ASP_AppData.engineData[i].engine))
        {
            runningCount++;
        }
    }
    if (runningCount != 0)
    {
        CFE_EVS_SendEvent
            (ASP_CONFIG_EID, CFE_EVS_EventType_ERROR,
             "Cannot update configuration table when %u scripts are running.",
             runningCount);
        return CFE_STATUS_VALIDATION_FAILURE;
    }

    /* Ensure the size of all code and data areas does not exceed the total
       amount of memory reserved. */
    size_t dataEntrySize = AspDataEntrySize();
    size_t byteCount = 0;
    for (unsigned i = 0; i < ASP_MAX_ENGINES; i++)
    {
        ASP_EngineConfig_t *engineConfig = configTable->engineConfigs + i;

        /* Use only those entries that specify size of both code and data. */
        uint8_t pageCount = (uint8_t)engineConfig->pageCount;
        size_t pageSize = (size_t)engineConfig->pageSize;
        size_t codeByteCount = (size_t)(pageCount*pageSize);
        size_t dataByteCount =
            dataEntrySize * (size_t)engineConfig->dataEntryCount;
        if (codeByteCount == 0 || dataByteCount == 0)
            continue;

        byteCount += codeByteCount;
        byteCount += dataEntrySize * engineConfig->dataEntryCount;
    }
    if (byteCount > ASP_MAX_ENGINE_MEMORY)
    {
        CFE_EVS_SendEvent
            (ASP_CONFIG_EID, CFE_EVS_EventType_ERROR,
             "Not enough memory for configuration."
             " Have %ld bytes; need %ld.",
             (unsigned long)ASP_MAX_ENGINE_MEMORY,
             (unsigned long)byteCount);
        return CFE_STATUS_VALIDATION_FAILURE;
    }

    return CFE_SUCCESS;
}

static CFE_Status_t HandleConfigTableLoad(void)
{
    CFE_Status_t status = CFE_SUCCESS;

    /* Acquire access to the configuration table. */
    ASP_ConfigTable_t *configTable;
    status = CFE_TBL_GetAddress
        ((void **)&configTable, ASP_AppData.configTableHandle);
    if (status != CFE_SUCCESS && status != CFE_TBL_INFO_UPDATED)
    {
        CFE_EVS_SendEvent
            (ASP_CONFIG_EID, CFE_EVS_EventType_ERROR,
             "Error accessing configuration table, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    ASP_AppData.maxInstructionsPerKick =
    ASP_AppData.remainingInstructionCount =
        configTable->maxInstructionsPerKick;

    /* Process each script engine. */
    ASP_AppData.enginesMask = 0;
    ASP_AppData.enabledEnginesMask = 0;
    ASP_AppData.enabledEnginesCount = 0;
    ASP_AppData.currentEngineIndex = 0;
    size_t dataEntrySize = AspDataEntrySize();
    size_t engineMemoryOffset = 0;
    AspRunResult aspRunResult = AspRunResult_OK;
    for (unsigned i = 0; i < ASP_MAX_ENGINES; i++)
    {
        ASP_EngineConfig_t *engineConfig =
            configTable->engineConfigs + i;

        /* Determine sizes of code and data areas. */
        uint8_t pageCount = (uint8_t)engineConfig->pageCount;
        size_t pageSize = (size_t)engineConfig->pageSize;
        size_t codeByteCount = (size_t)(pageCount * pageSize);
        uint8_t *codeOffset = ASP_AppData.engineMemory + engineMemoryOffset;
        uint8_t *dataOffset = codeOffset + codeByteCount;
        size_t dataByteCount =
            dataEntrySize * (size_t)engineConfig->dataEntryCount;
        if (codeByteCount == 0 || dataByteCount == 0)
        {
            /* Unused engine. */
            memset
                (ASP_AppData.engineData + i, 0,
                 sizeof *ASP_AppData.engineData);
            continue;
        }

        /* Initialize the engine. */
        aspRunResult = AspInitialize
            (&ASP_AppData.engineData[i].engine,
             codeOffset, codeByteCount, dataOffset, dataByteCount,
             &AspAppSpec_asp_script_api, &ASP_AppData.engineData[i].context);
        if (aspRunResult != AspRunResult_OK)
            break;

        /* Set up engine code paging. */
        aspRunResult = AspSetCodePaging
            (&ASP_AppData.engineData[i].engine,
             pageCount, pageSize, CFSAspCodePageReader);
        if (aspRunResult != AspRunResult_OK)
            break;

        /* Initialize the engine's context. */
        memset
            (&ASP_AppData.engineData[i].context, 0,
             sizeof ASP_AppData.engineData[i].context);

        /* Initialize script file descriptor to be undefined. */
        ASP_AppData.engineData[i].scriptFile = OS_OBJECT_ID_UNDEFINED;

        /* Keep track of initialized engines. */
        ASP_AppData.enginesMask |= 1 << i;
        engineMemoryOffset += codeByteCount + dataByteCount;
        ASP_AppData.enabledEnginesCount++;
    }

    /* Release access to the configuration table. */
    status = CFE_TBL_ReleaseAddress(ASP_AppData.configTableHandle);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_CONFIG_EID, CFE_EVS_EventType_ERROR,
             "Error releasing access to configuration table, 0x%08lX",
             (unsigned long)status);
        return status;
    }

    /* Check for engine initialization error. */
    if (aspRunResult != AspRunResult_OK)
    {
        CFE_EVS_SendEvent
            (ASP_CONFIG_EID, CFE_EVS_EventType_ERROR,
             "Error initializing Asp engine, 0x%04lX",
             (unsigned long)aspRunResult);
        return CFE_STATUS_VALIDATION_FAILURE;
    }

    /* Enable all configured engines. */
    ASP_AppData.enabledEnginesMask = ASP_AppData.enginesMask;

    return CFE_SUCCESS;
}

static void ProcessRequest(const CFE_MSG_Message_t *msg)
{
    CFE_Status_t status = CFE_SUCCESS;

    /* Extract message ID. */
    CFE_SB_MsgId_t msgId;
    status = CFE_MSG_GetMsgId(msg, &msgId);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_ERR_EID, CFE_EVS_EventType_ERROR,
             "ProcessRequest GetMsgId error: 0x%X",
             (unsigned)status);
        return;
    }

    /* Manage any pending updates to the configuration table. */
    status = CFE_TBL_Manage(ASP_AppData.configTableHandle);
    if (status == CFE_TBL_INFO_UPDATED)
        HandleConfigTableLoad();

    switch (CFE_SB_MsgIdToValue(msgId))
    {
        case ASP_CMD_MID:
            ProcessCommand(msg);
            break;

        case ASP_SEND_HK_MID:
            ReportHousekeepingTlm(msg);
            break;

        default:
            CFE_EVS_SendEvent
                (ASP_INVALID_MSGID_ERR_EID, CFE_EVS_EventType_ERROR,
                 "Invalid command message, msgId 0x%X",
                 (unsigned)CFE_SB_MsgIdToValue(msgId));
            break;
    }
}

static void ProcessCommand(const CFE_MSG_Message_t *msg)
{
    CFE_Status_t status = CFE_SUCCESS;

    /* Extract the command's function code. */
    CFE_MSG_FcnCode_t fcnCode;
    status = CFE_MSG_GetFcnCode(msg, &fcnCode);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_ERR_EID, CFE_EVS_EventType_ERROR,
             "ProcessCommand GetFcnCode Error: 0x%X",
             (unsigned)status);
        return;
    }

    /* Process known ASP app ground commands. */
    switch (fcnCode)
    {
        case ASP_NOOP_CC:
            ProcessNoopCommand(msg);
            break;

        case ASP_RESET_COUNTERS_CC:
            ProcessResetCountersCommand(msg);
            break;

        case ASP_RESET_ALL_ENGINES_CC:
            ProcessResetAllEnginesCommand(msg);
            break;

        case ASP_KICK_CC:
            ProcessKickCommand(msg);
            break;

        case ASP_START_SCRIPT_CC:
            ProcessStartScriptCommand(msg);
            break;

        case ASP_STOP_SCRIPTS_CC:
            ProcessStopScriptsCommand(msg);
            break;

        case ASP_ENABLE_ENGINES_CC:
            ProcessEnableEnginesCommand(msg);
            break;

        case ASP_DISABLE_ENGINES_CC:
            ProcessDisableEnginesCommand(msg);
            break;

        default:
            CFE_EVS_SendEvent
                (ASP_INVALID_FCN_ERR_EID, CFE_EVS_EventType_ERROR,
                 "Invalid function code %d",
                 fcnCode);
            break;
    }
}

static void ProcessNoopCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_NoopCmd_t)))
        return;

    CFE_EVS_SendEvent
        (ASP_COMMAND_NOOP_EID, CFE_EVS_EventType_INFORMATION,
         "NOOP command: Version %d.%d.%d.%d",
         ASP_MAJOR_VERSION, ASP_MINOR_VERSION,
         ASP_REVISION, ASP_MISSION_REV);

    ASP_AppData.commandCount++;
}

static void ProcessResetCountersCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_ResetCountersCmd_t)))
        return;

    ASP_AppData.commandCount = 0;
    ASP_AppData.errorCount = 0;

    CFE_EVS_SendEvent
        (ASP_COMMAND_RESET_COUNTERS_EID, CFE_EVS_EventType_INFORMATION,
         "Counters reset");
}

static void ProcessResetAllEnginesCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_ResetAllEnginesCmd_t)))
        return;

    /* Close the context of each configured engine. */
    for (unsigned i = 0; i < ASP_MAX_ENGINES; i++)
    {
        /* Skip inactive engines. */
        if ((ASP_AppData.enginesMask & 1U << i) == 0)
            continue;
        ASP_EngineData_t *engineData = ASP_AppData.engineData + i;

        CloseEngineContext(&engineData->context);
    }

    /* Don't validate, just clobber. */
    HandleConfigTableLoad();

    CFE_EVS_SendEvent
        (ASP_COMMAND_RESET_ALL_ENGINES_EID, CFE_EVS_EventType_INFORMATION,
         "ASP: All engines reset");

    ASP_AppData.commandCount++;
}

static void ProcessKickCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_KickCmd_t)))
        return;

    /* Allow the maximum number of instructions to execute until the next kick
       command is received. Note that if instruction execution limiting is not
       enabled, this command has no effect. */
    if (ASP_AppData.maxInstructionsPerKick > 0)
        ASP_AppData.remainingInstructionCount =
            ASP_AppData.maxInstructionsPerKick;

    ASP_AppData.commandCount++;
}

static void ProcessStartScriptCommand(const CFE_MSG_Message_t *msg)
{
    CFE_Status_t status = CFE_SUCCESS;

    if (!VerifyCommandLength(msg, sizeof(ASP_StartScriptCmd_t)))
        return;

    const ASP_StartScriptCmd_t *cmd = (const ASP_StartScriptCmd_t *)msg;

    /* Validate specified engine index. */
    if (cmd->engineIndex >= ASP_MAX_ENGINES)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Invalid engine index %u",
             cmd->engineIndex);
        ASP_AppData.errorCount++;
        return;
    }
    if ((ASP_AppData.enginesMask & 1 << cmd->engineIndex) == 0)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Engine #%u is not configured",
             cmd->engineIndex);
        ASP_AppData.errorCount++;
        return;
    }
    if ((ASP_AppData.enabledEnginesMask & 1 << cmd->engineIndex) == 0)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Engine #%u is not enabled",
             cmd->engineIndex);
        ASP_AppData.errorCount++;
        return;
    }
    AspEngine *engine = &ASP_AppData.engineData[cmd->engineIndex].engine;

    /* Ensure the selected engine is not already running a script. */
    if (AspIsRunnable(engine))
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Engine #%u is already running a script",
             cmd->engineIndex);
        ASP_AppData.errorCount++;
        return;
    }

    /* Reset the engine prior to loading the code. This covers cases where the
       engine is not running a script, but it is not in a state that's ready to
       load new script code. */
    AspRunResult resetResult = AspReset(engine);
    if (resetResult != AspRunResult_OK)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Error resetting engine #%u, 0x%04X",
             cmd->engineIndex, (unsigned)resetResult);
        ASP_AppData.errorCount++;
        return;
    }

    /* Open the script file. */
    status = OS_OpenCreate
        (&ASP_AppData.engineData[cmd->engineIndex].scriptFile,
         cmd->scriptFileName, 0, OS_READ_ONLY);
    if (status != CFE_SUCCESS)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Error opening script %s, 0x%08X",
             cmd->scriptFileName, (unsigned)status);
        ASP_AppData.errorCount++;
        return;
    }

    /* Page the script file. */
    AspAddCodeResult pageCodeResult = AspPageCode
        (engine, &ASP_AppData.engineData[cmd->engineIndex].scriptFile);
    if (pageCodeResult != AspAddCodeResult_OK)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Error paging script into engine #%u, 0x%04X",
             cmd->engineIndex, (unsigned)pageCodeResult);
        (void)OS_close(ASP_AppData.engineData[cmd->engineIndex].scriptFile);
        ASP_AppData.engineData[cmd->engineIndex].scriptFile =
            OS_OBJECT_ID_UNDEFINED;
        ASP_AppData.errorCount++;
        return;
    }

    /* Set arguments. */
    AspRunResult argumentsResult = AspSetArgumentsString
        (engine, cmd->arguments);
    if (argumentsResult != AspRunResult_OK)
    {
        CFE_EVS_SendEvent
            (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_ERROR,
             "Error setting script arguments for engine #%u, 0x%04X",
             cmd->engineIndex, (unsigned)argumentsResult);
        (void)OS_close(ASP_AppData.engineData[cmd->engineIndex].scriptFile);
        ASP_AppData.engineData[cmd->engineIndex].scriptFile =
            OS_OBJECT_ID_UNDEFINED;
        ASP_AppData.errorCount++;
        return;
    }

    /* Prepare the engine's context. */
    ASP_EngineContext_t *context =
        &ASP_AppData.engineData[cmd->engineIndex].context;
    memset(context, 0, sizeof *context );
    context->engineIndex = cmd->engineIndex;
    context->isWaiting = cmd->startLater != 0;
    context->abortOnTimeout = true;
    context->noTimeout = true;
    if (cmd->startLater != 0)
        context->wakeupTime = cmd->startTime;
    context->defaultPollPeriod.Seconds =
        ASP_DEFAULT_ENGINE_POLL_PERIOD_MS / 1000,
    context->defaultPollPeriod.Subseconds = CFE_TIME_Micro2SubSecs
        (ASP_DEFAULT_ENGINE_POLL_PERIOD_MS % 1000 * 1000),
    context->pipeId = CFE_SB_INVALID_PIPE;

    CFE_EVS_SendEvent
        (ASP_COMMAND_START_SCRIPT_EID, CFE_EVS_EventType_INFORMATION,
         "Starting script in engine #%d: %s %s",
         cmd->engineIndex, cmd->scriptFileName, cmd->arguments);

    /* Update engine health telemetry items, and then send a housekeeping
       telemetry message to ensure the script startup gets captured. */
    ASP_EngineStatusTlm_t *engineStatusTlm =
            ASP_AppData.hkTlm.engineStatuses + cmd->engineIndex;
    memset(engineStatusTlm, 0, sizeof *engineStatusTlm);
    engineStatusTlm->isRunning = AspIsRunnable
        (&ASP_AppData.engineData[cmd->engineIndex].engine);
    engineStatusTlm->lowFreeDataMemoryCount = AspLowFreeCount
        (&ASP_AppData.engineData[cmd->engineIndex].engine);
    ReportHousekeepingTlm(NULL);

    ASP_AppData.commandCount++;
}

static void ProcessStopScriptsCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_StopScriptsCmd_t)))
        return;

    const ASP_StopScriptsCmd_t *cmd = (const ASP_StopScriptsCmd_t *)msg;

    for (unsigned i = 0; i < ASP_MAX_ENGINES; i++)
    {
        /* Skip inactive and unselected engines. */
        if ((ASP_AppData.enginesMask & 1U << i) == 0 ||
            (cmd->enginesMask & 1U << i) == 0)
            continue;
        ASP_EngineData_t *engineData = ASP_AppData.engineData + i;

        /* Check whether the engine is currently running a script. */
        bool wasRunning = AspIsRunnable(&engineData->engine);

        /* Reset the engine and its context. */
        AspReset(&engineData->engine);
        CloseEngineContext(&engineData->context);

        /* Report the stop as appropriate. */
        if (wasRunning)
        {
            CFE_EVS_SendEvent
                (ASP_COMMAND_STOP_SCRIPTS_EID, CFE_EVS_EventType_INFORMATION,
                 "Engine #%u stopped", i);
        }
        else
        {
            CFE_EVS_SendEvent
                (ASP_COMMAND_STOP_SCRIPTS_EID, CFE_EVS_EventType_INFORMATION,
                 "No script was running in engine #%u", i);
        }
    }

    ASP_AppData.commandCount++;
}

static void ProcessEnableEnginesCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_EnableEnginesCmd_t)))
        return;

    const ASP_EnableEnginesCmd_t *cmd = (const ASP_EnableEnginesCmd_t *)msg;

    /* Enable all specified and configured engines. */
    ASP_AppData.enabledEnginesMask |=
        (cmd->enginesMask & ASP_AppData.enginesMask);

    ASP_AppData.commandCount++;
}

static void ProcessDisableEnginesCommand(const CFE_MSG_Message_t *msg)
{
    if (!VerifyCommandLength(msg, sizeof(ASP_DisableEnginesCmd_t)))
        return;

    const ASP_DisableEnginesCmd_t *cmd = (const ASP_DisableEnginesCmd_t *)msg;

    /* Disable all specified engines. */
    ASP_AppData.enabledEnginesMask &= ~cmd->enginesMask;

    ASP_AppData.commandCount++;
}

static bool VerifyCommandLength
    (const CFE_MSG_Message_t *msg, uint16 expectedLength)
{
    CFE_Status_t status = CFE_SUCCESS;
    bool result = true;

    /* Obtain the command length. */
    CFE_MSG_Size_t actualLength;
    status = CFE_MSG_GetSize(msg, &actualLength);
    if (status != CFE_SUCCESS)
    {
        CFE_SB_MsgId_t msgId = CFE_SB_ValueToMsgId(0);
        CFE_MSG_GetMsgId(msg, &msgId);
        CFE_EVS_SendEvent
            (ASP_LEN_ERR_EID, CFE_EVS_EventType_ERROR,
             "Missing message length: msgId 0x%X, status 0x%08X",
             (unsigned)CFE_SB_MsgIdToValue(msgId),
             (unsigned)status);
        result = false;
    }

    /* Verify the command length. */
    if (result && expectedLength != actualLength)
    {
        CFE_SB_MsgId_t msgId = CFE_SB_ValueToMsgId(0);
        CFE_MSG_FcnCode_t fcnCode = 0;
        CFE_MSG_GetMsgId(msg, &msgId);
        CFE_MSG_GetFcnCode(msg, &fcnCode);
        CFE_EVS_SendEvent
            (ASP_LEN_ERR_EID, CFE_EVS_EventType_ERROR,
             "Unexpected message length: "
             "msgId 0x%X, fcn %u, len %lu, expected %lu",
             (unsigned)CFE_SB_MsgIdToValue(msgId),
             (unsigned)fcnCode,
             (unsigned long)actualLength,
             (unsigned long)expectedLength);
        result = false;
        ASP_AppData.errorCount++;
    }

    return result;
}

static void ReportHousekeepingTlm(const CFE_MSG_Message_t *msg)
{
    /* Update the command counters. */
    ASP_AppData.hkTlm.commandErrorCount = ASP_AppData.errorCount;
    ASP_AppData.hkTlm.commandCount = ASP_AppData.commandCount;

    /* Update engine statuses. */
    ASP_AppData.hkTlm.enginesMask = ASP_AppData.enginesMask;
    ASP_AppData.hkTlm.enabledEnginesMask = ASP_AppData.enabledEnginesMask;
    ASP_AppData.hkTlm.enabledEnginesCount = ASP_AppData.enabledEnginesCount;

    /* Send the housekeeping telemetry message. */
    CFE_SB_TimeStampMsg(&ASP_AppData.hkTlm.tlmHeader.Msg);
    CFE_SB_TransmitMsg(&ASP_AppData.hkTlm.tlmHeader.Msg, true);
}

static int32 StepEngines(void)
{
    /* Try running one instruction for each active engine. In the process,
       maintain the least amount of time before any script could run again. */
    int32 leastWaitTimeMs = -1; /* forever */
    uint8_t *currentEngineIndex = &ASP_AppData.currentEngineIndex;
    for (unsigned i = 0;
         i < ASP_MAX_ENGINES &&
         (ASP_AppData.maxInstructionsPerKick <= 0 ||
          ASP_AppData.remainingInstructionCount > 0);
         i++,
         *currentEngineIndex = (*currentEngineIndex + 1U) % ASP_MAX_ENGINES)
    {
        /* Skip inactive engines. */
        if ((ASP_AppData.enginesMask & 1U << *currentEngineIndex) == 0)
            continue;
        ASP_EngineData_t *engineData =
            ASP_AppData.engineData + *currentEngineIndex;
        ASP_EngineStatusTlm_t *engineStatusTlm =
            ASP_AppData.hkTlm.engineStatuses + i;

        /* Check whether the engine can currently run a script. */
        if (!AspIsRunnable(&engineData->engine))
            continue;

        /* For scripts that are waiting, check whether the wait is over. */
        if (engineData->context.isWaiting)
        {
            CFE_TIME_SysTime_t now = CFE_TIME_GetTime();
            CFE_TIME_Compare_t compareResult = CFE_TIME_Compare
                (now, engineData->context.wakeupTime);
            if (compareResult == CFE_TIME_A_LT_B)
            {
                /* Maintain the smallest wait time. */
                CFE_TIME_SysTime_t waitTime = CFE_TIME_Subtract
                    (engineData->context.wakeupTime, now);
                int32 waitTimeMs =
                    (int32)waitTime.Seconds * 1000 +
                    (int32)CFE_TIME_Sub2MicroSecs(waitTime.Subseconds) / 1000;
                if (leastWaitTimeMs == -1 || waitTimeMs < leastWaitTimeMs)
                    leastWaitTimeMs = waitTimeMs;

                continue;
            }
            engineData->context.isWaiting = false;
        }

        /* Advance the script. Note that stepping the script may cause the
           script to start waiting (again), but that will be handled in a
           subsequent call. */
        if (ASP_AppData.maxInstructionsPerKick > 0)
            ASP_AppData.remainingInstructionCount--;
        AspRunResult runResult = AspStep(&engineData->engine);

        /* Update engine health telemetry items. */
        memset(engineStatusTlm, 0, sizeof *engineStatusTlm);
        engineStatusTlm->isRunning = AspIsRunnable(&engineData->engine);
        engineStatusTlm->isWaiting = engineData->context.isWaiting;
        if (engineData->context.isWaiting)
            engineStatusTlm->wakeupTime = engineData->context.wakeupTime;
        engineStatusTlm->isWaitingForMessage =
            engineData->context.pipeId != CFE_SB_INVALID_PIPE;
        engineStatusTlm->runResult = (uint16)runResult;
        engineStatusTlm->programCounter = (uint32)AspProgramCounter
            (&engineData->engine);
        engineStatusTlm->lowFreeDataMemoryCount = (uint32)AspLowFreeCount
            (&engineData->engine);

        /* Handle the step result. */
        switch (runResult)
        {
            case AspRunResult_OK:
                leastWaitTimeMs = 0;
                break;

            case AspRunResult_Complete:
                CFE_EVS_SendEvent
                    (ASP_COMMAND_START_SCRIPT_EID,
                     CFE_EVS_EventType_INFORMATION,
                     "Script in engine #%u ended successfully",
                     *currentEngineIndex);
                CloseEngineContext(&engineData->context);
                (void)OS_close(engineData->scriptFile);
                engineData->scriptFile = OS_OBJECT_ID_UNDEFINED;
                break;

            default:
                CFE_EVS_SendEvent
                    (ASP_COMMAND_START_SCRIPT_EID,
                     CFE_EVS_EventType_ERROR,
                     "Script in engine #%u ended with error 0x%04X, pc=0x%07lX",
                     *currentEngineIndex,
                     (unsigned)runResult,
                     (unsigned long)AspProgramCounter(&engineData->engine));
                CloseEngineContext(&engineData->context);
                (void)OS_close(engineData->scriptFile);
                engineData->scriptFile = OS_OBJECT_ID_UNDEFINED;
                break;
        }
    }

    /* Indicate the least amount of time before any script could run again. */
    return leastWaitTimeMs;
}

static void CloseEngineContext(ASP_EngineContext_t *context)
{
    if (context->pipeId != CFE_SB_INVALID_PIPE)
    {
        CFE_SB_DeletePipe(context->pipeId);
        context->pipeId = CFE_SB_INVALID_PIPE;
    }

    memset(context, 0, sizeof *context);
}

static AspRunResult CFSAspCodePageReader
    (void *id, uint32_t offset, size_t *size, void *codePage)
{
    osal_id_t *scriptFile = (osal_id_t *)id;

    /* Seek to the given offset within the file. */
    int32 seek_result = OS_lseek(*scriptFile, (int32)offset, OS_SEEK_SET);
    if (seek_result < 0)
    {
        *size = 0;
        return AspRunResult_Application;
    }

    /* Read the code page from the file. */
    int32 read_result = OS_read(*scriptFile, codePage, *size);
    if (read_result < 0)
    {
        *size = 0;
        return AspRunResult_Application;
    }

    /* Indicate the number of bytes read. */
    *size = read_result;

    return AspRunResult_OK;
}
