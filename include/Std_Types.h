/**
 * @file Std_Types.h
 * @brief AUTOSAR-style standard types used across the MCAL drivers.
 */
#ifndef STD_TYPES_H
#define STD_TYPES_H

#include <stdint.h>
#include <stddef.h>

typedef uint8_t  uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint8_t  boolean;

typedef uint8 Std_ReturnType;

#define E_OK      ((Std_ReturnType)0x00u)
#define E_NOT_OK  ((Std_ReturnType)0x01u)

#ifndef TRUE
#define TRUE  ((boolean)1u)
#endif
#ifndef FALSE
#define FALSE ((boolean)0u)
#endif

#ifndef NULL_PTR
#define NULL_PTR ((void *)0)
#endif

#endif /* STD_TYPES_H */
