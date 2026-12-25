#ifndef _PSTORE_HOST_UEFI_H_
#define _PSTORE_HOST_UEFI_H_

#include <stddef.h>
#include <stdint.h>

typedef uint8_t   UINT8;
typedef uint32_t  UINT32;
typedef int32_t   INT32;
typedef uint64_t  UINT64;
typedef size_t    UINTN;
typedef uint8_t   BOOLEAN;
typedef char      CHAR8;
typedef void      VOID;

#define TRUE    ((BOOLEAN)1)
#define FALSE   ((BOOLEAN)0)
#define CONST   const
#define EFIAPI
#define IN
#define OUT
#define STATIC  static

#endif
