/**
 * @file Reg_Access.h
 * @brief Register access macros.
 *
 * On the target these are plain volatile accesses. With REG_ACCESS_HOOKS
 * defined (host tests only) every access goes through a function, so a test
 * can model side effects that RAM does not have, such as flags that clear
 * when DR is read.
 */
#ifndef REG_ACCESS_H
#define REG_ACCESS_H

#include "Std_Types.h"

#ifdef REG_ACCESS_HOOKS
uint32 Reg_Read(const volatile uint32 *reg);
void   Reg_Write(volatile uint32 *reg, uint32 value);
#define REG_READ(reg)         Reg_Read(&(reg))
#define REG_WRITE(reg, value) Reg_Write(&(reg), (value))
#else
#define REG_READ(reg)         (reg)
#define REG_WRITE(reg, value) ((reg) = (value))
#endif

#endif /* REG_ACCESS_H */
