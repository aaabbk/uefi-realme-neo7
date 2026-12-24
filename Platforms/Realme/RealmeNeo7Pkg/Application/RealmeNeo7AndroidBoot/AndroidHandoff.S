// SPDX-License-Identifier: BSD-2-Clause-Patent
//
// Enter the stock Android arm64 Image after the caller has copied it to
// 0x40000000. x0 is the live FDT, x1 is the Image entry. The sequence mirrors
// the working YukinoXNU LK hand-off: mask interrupts, clear the EL1
// MMU/cache bits, drop pending generic timers, invalidate the instruction
// cache, then ask MT6989 ATF to enter the kernel (SMC 0xC2000115). The direct
// branch is only the fallback if ATF returns.
//
#include <AsmMacroLib.h>

ASM_FUNC (AndroidHandoff)
  msr   daifset, #0xf
  mrs   x9, sctlr_el1
  movz  x10, #0x1005
  movk  x10, #0x4, lsl #16
  bic   x9, x9, x10
  msr   sctlr_el1, x9
  isb
  tlbi  vmalle1
  dsb   sy
  isb

  mov   x20, x0                 // live FDT
  mov   x21, x1                 // Image entry

  msr   cntp_ctl_el0, xzr
  msr   cntp_cval_el0, xzr
  msr   cntv_ctl_el0, xzr
  msr   cntv_cval_el0, xzr
  isb
  dsb   sy
  ic    iallu
  dsb   sy
  isb

  movz  x0, #0x0115
  movk  x0, #0xc200, lsl #16
  mov   x1, x21
  mov   x2, x20
  mov   x3, xzr
  mov   x4, #1
  smc   #0

  mov   x0, x20
  mov   x1, xzr
  mov   x2, xzr
  mov   x3, xzr
  br    x21
