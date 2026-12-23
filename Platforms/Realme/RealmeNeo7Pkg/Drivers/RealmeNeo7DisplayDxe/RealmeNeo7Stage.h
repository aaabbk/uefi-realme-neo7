#ifndef _REALMENEO7_STAGE_H_
#define _REALMENEO7_STAGE_H_

#include <Uefi.h>
#include <Library/DebugLib.h>

//
// The rothko display driver used a RothkoStage() helper (a debug-register
// breadcrumb) that is not part of the public tree. Keep the same call sites
// and report the stage through DEBUG so the first bring-up build links and
// the stage sequence is visible in the firmware log.
//
STATIC
VOID
RealmeNeo7Stage (
  IN UINT32  Stage
  )
{
  DEBUG ((DEBUG_WARN, "REALMENEO7: stage %u\n", Stage));
}

#endif
