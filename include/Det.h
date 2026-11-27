/**
 * @file Det.h
 * @brief Minimal Default Error Tracer: drivers report API misuse here
 *        (null pointers, uninitialised driver, invalid channel...).
 */
#ifndef DET_H
#define DET_H

#include "Std_Types.h"

#define DET_MODULE_UART  ((uint16)82u)
#define DET_MODULE_ADC   ((uint16)123u)

typedef struct {
    uint16 moduleId;
    uint8  apiId;
    uint8  errorId;
} Det_ErrorType;

void   Det_ReportError(uint16 moduleId, uint8 apiId, uint8 errorId);
uint32 Det_GetErrorCount(void);
Det_ErrorType Det_GetLastError(void);
void   Det_Reset(void);

#endif /* DET_H */
