#include "asp_app.h"
#include "asp_msg.h"
#include "asp_script_api.h"
#include <cfe.h>

AspRunResult AspFunc_report
    (AspEngine *engine,
     AspDataEntry *message,
     AspDataEntry **returnValue)
{
    const ASP_EngineContext_t *context =
        (ASP_EngineContext_t *)AspContext(engine);
    const ASP_EngineStatusTlm_t *engineStatusTlm = context->engineStatusTlm;

    /* Initialize and fill a progress telemetry message. */
    ASP_ProgressTlm_t msg;
    CFE_MSG_Init
        (&msg.tlmHeader.Msg,
         CFE_SB_ValueToMsgId(ASP_PROGRESS_TLM_MID),
         sizeof msg);
    msg.stepCount = engineStatusTlm->stepCount;
    msg.programCounter = engineStatusTlm->programCounter;
    msg.engineIndex = context->engineIndex;
    AspStringValue(engine, message, 0, msg.message, 0, sizeof msg.message - 1);

    /* Send the progress telemetry message. */
    CFE_SB_TimeStampMsg(&msg.tlmHeader.Msg);
    CFE_SB_TransmitMsg(&msg.tlmHeader.Msg, true);

    return AspRunResult_OK;
}
