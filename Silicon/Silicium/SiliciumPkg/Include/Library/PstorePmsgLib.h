/** @file
  Shared pmsg ownership contract for the realme Neo7 pstore DBGC ring.

  UEFI owns one boot-delimited segment of the 512 KiB pmsg ring, Android owns
  the following segment, and XNU writes its transitional diagnostic console
  into the same ring until the xnu-partition Log block is qualified.

  Copyright (c) 2026, realme Neo7 UniXNU contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef _PSTORE_PMSG_LIB_H_
#define _PSTORE_PMSG_LIB_H_

#include <Uefi.h>

//
// pmsg-ramoops-0: the last 512 KiB of the 0xE0000 pstore reservation.
//
#define PSTORE_PMSG_PHYS_BASE   0x480F0000ULL
#define PSTORE_PMSG_SIZE        0x00080000U

//
// The UEFI boot may consume at most 64 KiB of the ring. The two boundary
// lines are reserved inside that budget, so the Android marker can always be
// written even after the console quota is exhausted.
//
#define PSTORE_PMSG_QUOTA       0x00010000U

#define PSTORE_PMSG_UEFI_BEGIN_TEXT    "==UNXNU-PMSG-UEFI-BEGIN=="
#define PSTORE_PMSG_UEFI_BEGIN_LINE    PSTORE_PMSG_UEFI_BEGIN_TEXT "\r\n"
#define PSTORE_PMSG_ANDROID_BEGIN_TEXT "==UNXNU-PMSG-ANDROID-BEGIN=="
#define PSTORE_PMSG_ANDROID_BEGIN_LINE PSTORE_PMSG_ANDROID_BEGIN_TEXT "\r\n"
#define PSTORE_PMSG_XNU_BANNER         "REALME NEO7 XNU boot (UniXNU ramoops)"

#define PSTORE_PMSG_UEFI_LINE_LENGTH    (sizeof (PSTORE_PMSG_UEFI_BEGIN_LINE) - 1)
#define PSTORE_PMSG_ANDROID_LINE_LENGTH (sizeof (PSTORE_PMSG_ANDROID_BEGIN_LINE) - 1)

//
// Console bytes written after the UEFI marker, excluding the two reserved
// boundary lines. UEFI marker + console data + Android marker <= 64 KiB.
//
#define PSTORE_PMSG_UEFI_DATA_LIMIT \
  (PSTORE_PMSG_QUOTA - PSTORE_PMSG_UEFI_LINE_LENGTH - PSTORE_PMSG_ANDROID_LINE_LENGTH)

//
// A pmsg segment is expressed as half-open [Start, Start + Length) into the
// linear chronological text returned by the DBGC reader.
//
typedef struct {
  UINTN    AndroidStart;
  UINTN    AndroidLength;
  UINTN    XnuStart;
  UINTN    XnuLength;
  UINTN    UefiStart;
  UINTN    UefiLength;
  BOOLEAN  AndroidFound;
  BOOLEAN  XnuFound;
  BOOLEAN  UefiFound;
} PSTORE_PMSG_VIEW;

/**
  Append the marker that starts this UEFI boot's segment.

  A valid DBGC header is appended to, never reset or cleared. Only an invalid
  or empty header is initialized; existing bytes are not zeroed.
**/
VOID
EFIAPI
PstorePmsgBegin (
  VOID
  );

/**
  Append the marker placed immediately before entering the Android kernel.

  This is called after ExitBootServices, but before the last write that
  disables the MMU/caches and issues the ATF hand-off SMC.
**/
VOID
EFIAPI
PstorePmsgAndroidBegin (
  VOID
  );

/**
  Append UEFI console bytes while enforcing the per-boot pmsg quota.

  Writes that would exceed the quota are dropped; the caller keeps drawing to
  the screen. A valid DBGC ring is never reset here.
**/
VOID
EFIAPI
PstorePmsgWrite (
  IN CONST UINT8  *Data,
  IN UINTN         Length
  );

/**
  Split linear pmsg text at the UEFI and Android boundary lines.

  The newest UEFI segment, the preceding Android segment and the newest XNU
  transitional banner are reported independently. Missing boundaries are
  reported through the Found fields; no fallback text is invented here.
**/
VOID
EFIAPI
PstorePmsgView (
  IN CONST UINT8       *Text,
  IN UINTN              TextLength,
  OUT PSTORE_PMSG_VIEW  *View
  );

#endif
