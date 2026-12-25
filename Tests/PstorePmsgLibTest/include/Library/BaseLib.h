#ifndef _PSTORE_HOST_BASELIB_H_
#define _PSTORE_HOST_BASELIB_H_

#include <Uefi.h>

static inline VOID
MemoryFence (
  VOID
  )
{
  __sync_synchronize ();
}

#endif
