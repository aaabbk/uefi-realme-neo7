#ifndef _PSTORE_HOST_BASEMEMORYLIB_H_
#define _PSTORE_HOST_BASEMEMORYLIB_H_

#include <Uefi.h>
#include <string.h>

static inline VOID
CopyMem (
  VOID        *Destination,
  CONST VOID  *Source,
  UINTN        Length
  )
{
  memcpy (Destination, Source, Length);
}

static inline VOID
ZeroMem (
  VOID   *Buffer,
  UINTN  Length
  )
{
  memset (Buffer, 0, Length);
}

#endif
