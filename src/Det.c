/**
 * @file Det.c
 * @brief Default Error Tracer. On target, set a breakpoint in Det_ReportError
 *        to catch driver misuse during development.
 */
#include "Det.h"

static uint32        det_errorCount;
static Det_ErrorType det_lastError;

void Det_ReportError(uint16 moduleId, uint8 apiId, uint8 errorId)
{
    det_errorCount++;
    det_lastError.moduleId = moduleId;
    det_lastError.apiId    = apiId;
    det_lastError.errorId  = errorId;
}

uint32 Det_GetErrorCount(void)
{
    return det_errorCount;
}

Det_ErrorType Det_GetLastError(void)
{
    return det_lastError;
}

void Det_Reset(void)
{
    det_errorCount         = 0u;
    det_lastError.moduleId = 0u;
    det_lastError.apiId    = 0u;
    det_lastError.errorId  = 0u;
}
