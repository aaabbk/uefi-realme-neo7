/** @file
  pmsg ownership helpers for the realme Neo7 UniXNU firmware.

  The pmsg zone is a shared DBGC ring at 0x480f0000. UEFI has to preserve a
  valid ring left by Android, keep its own writes bounded and leave explicit
  ASCII boundaries for the Logs application.

  Copyright (c) 2026, realme Neo7 UniXNU contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/PstorePmsgLib.h>

#define DBGC_SIGNATURE  0x43474244U

typedef struct {
  volatile UINT32  Signature;
  volatile INT32   Start;
  volatile INT32   Size;
  volatile UINT8   Data[];
} PSTORE_PMSG_RING;

STATIC
UINTN
PmsgBase (
  VOID
  )
{
#ifdef PSTORE_PMSG_HOST_TEST
  extern UINT8  gPstorePmsgTestRing[PSTORE_PMSG_SIZE];

  return (UINTN)gPstorePmsgTestRing;
#else
  return (UINTN)PSTORE_PMSG_PHYS_BASE;
#endif
}

STATIC
UINTN
PmsgCapacity (
  VOID
  )
{
  return PSTORE_PMSG_SIZE - sizeof (PSTORE_PMSG_RING);
}

STATIC
BOOLEAN
PmsgIsValid (
  IN CONST PSTORE_PMSG_RING  *Ring,
  IN UINTN                    Capacity
  )
{
  UINTN  Start;
  UINTN  Size;

  if (Ring->Signature != DBGC_SIGNATURE) {
    return FALSE;
  }

  if ((Ring->Start < 0) || (Ring->Size < 0)) {
    return FALSE;
  }

  Start = (UINTN)Ring->Start;
  Size  = (UINTN)Ring->Size;
  if ((Start >= Capacity) || (Size > Capacity)) {
    return FALSE;
  }

  if ((Size < Capacity) && (Start != Size)) {
    return FALSE;
  }

  return TRUE;
}

STATIC
VOID
PmsgInitialize (
  IN PSTORE_PMSG_RING  *Ring
  )
{
  Ring->Signature = DBGC_SIGNATURE;
  Ring->Start     = 0;
  Ring->Size      = 0;
  MemoryFence ();
}

STATIC
VOID
PmsgAppend (
  IN CONST UINT8  *Data,
  IN UINTN         Length
  )
{
  PSTORE_PMSG_RING  *Ring;
  UINTN             Capacity;
  UINTN             Start;
  UINTN             FirstPart;
  UINTN             NewSize;

  if (Length == 0) {
    return;
  }

  Ring     = (PSTORE_PMSG_RING *)(UINTN)PmsgBase ();
  Capacity = PmsgCapacity ();

  if (!PmsgIsValid (Ring, Capacity)) {
    PmsgInitialize (Ring);
  }

  if (Length > Capacity) {
    Data   += Length - Capacity;
    Length  = Capacity;
  }

  Start = (UINTN)Ring->Start;
  if ((UINTN)Ring->Size < Capacity) {
    NewSize = (UINTN)Ring->Size + Length;
    Ring->Size = (INT32)((NewSize > Capacity) ? Capacity : NewSize);
  }

  Ring->Start  = (INT32)((Start + Length) % Capacity);
  FirstPart    = Capacity - Start;
  if (FirstPart > Length) {
    FirstPart = Length;
  }

  CopyMem ((VOID *)(Ring->Data + Start), Data, FirstPart);
  if (FirstPart < Length) {
    CopyMem ((VOID *)Ring->Data, Data + FirstPart, Length - FirstPart);
  }

  MemoryFence ();
}

STATIC
BOOLEAN
PmsgRingMatches (
  IN CONST PSTORE_PMSG_RING  *Ring,
  IN UINTN                    Capacity,
  IN UINTN                    Offset,
  IN CONST CHAR8             *Needle,
  IN UINTN                    NeedleLength
  )
{
  UINTN  Index;

  for (Index = 0; Index < NeedleLength; Index++) {
    if (Ring->Data[(Offset + Index) % Capacity] != (UINT8)Needle[Index]) {
      return FALSE;
    }
  }

  return TRUE;
}

STATIC
BOOLEAN
PmsgFindLastInRing (
  IN CONST PSTORE_PMSG_RING  *Ring,
  IN UINTN                    Capacity,
  IN UINTN                    Start,
  IN UINTN                    Window,
  IN CONST CHAR8             *Needle,
  IN UINTN                    NeedleLength,
  OUT UINTN                  *FoundOffset
  )
{
  UINTN  Begin;
  UINTN  Index;
  UINTN  Candidate;

  if ((Window < NeedleLength) || (NeedleLength == 0)) {
    return FALSE;
  }

  Begin = (Start + Capacity - Window) % Capacity;
  for (Index = Window - NeedleLength + 1; Index > 0; Index--) {
    Candidate = (Begin + Index - 1) % Capacity;
    if (PmsgRingMatches (Ring, Capacity, Candidate, Needle, NeedleLength)) {
      *FoundOffset = Candidate;
      return TRUE;
    }
  }

  return FALSE;
}

STATIC
UINTN
FindLastBytes (
  IN CONST UINT8  *Data,
  IN UINTN         DataLength,
  IN CONST CHAR8  *Needle,
  IN UINTN         NeedleLength
  )
{
  UINTN  Index;
  UINTN  Last;
  UINTN  Byte;

  Last = (UINTN)-1;
  if ((Data == NULL) || (DataLength < NeedleLength) || (NeedleLength == 0)) {
    return Last;
  }

  for (Index = 0; Index + NeedleLength <= DataLength; Index++) {
    for (Byte = 0; Byte < NeedleLength; Byte++) {
      if (Data[Index + Byte] != (UINT8)Needle[Byte]) {
        break;
      }
    }

    if (Byte == NeedleLength) {
      Last = Index;
    }
  }

  return Last;
}

STATIC
UINTN
FindFirstBytes (
  IN CONST UINT8  *Data,
  IN UINTN         DataLength,
  IN CONST CHAR8  *Needle,
  IN UINTN         NeedleLength
  )
{
  UINTN  Index;
  UINTN  Byte;

  if ((Data == NULL) || (DataLength < NeedleLength) || (NeedleLength == 0)) {
    return (UINTN)-1;
  }

  for (Index = 0; Index + NeedleLength <= DataLength; Index++) {
    for (Byte = 0; Byte < NeedleLength; Byte++) {
      if (Data[Index + Byte] != (UINT8)Needle[Byte]) {
        break;
      }
    }

    if (Byte == NeedleLength) {
      return Index;
    }
  }

  return (UINTN)-1;
}

VOID
EFIAPI
PstorePmsgBegin (
  VOID
  )
{
  PSTORE_PMSG_RING  *Ring;

  Ring = (PSTORE_PMSG_RING *)(UINTN)PmsgBase ();
  if (!PmsgIsValid (Ring, PmsgCapacity ())) {
    PmsgInitialize (Ring);
  }

  PmsgAppend (
    (CONST UINT8 *)PSTORE_PMSG_UEFI_BEGIN_LINE,
    PSTORE_PMSG_UEFI_LINE_LENGTH
    );
}

VOID
EFIAPI
PstorePmsgAndroidBegin (
  VOID
  )
{
  PmsgAppend (
    (CONST UINT8 *)PSTORE_PMSG_ANDROID_BEGIN_LINE,
    PSTORE_PMSG_ANDROID_LINE_LENGTH
    );
}

VOID
EFIAPI
PstorePmsgWrite (
  IN CONST UINT8  *Data,
  IN UINTN         Length
  )
{
  PSTORE_PMSG_RING  *Ring;
  UINTN             Capacity;
  UINTN             Start;
  UINTN             Window;
  UINTN             Marker;
  UINTN             MarkerEnd;
  UINTN             Used;
  UINTN             Limit;

  if ((Data == NULL) || (Length == 0)) {
    return;
  }

  Ring     = (PSTORE_PMSG_RING *)(UINTN)PmsgBase ();
  Capacity = PmsgCapacity ();
  if (!PmsgIsValid (Ring, Capacity)) {
    return;
  }

  Start  = (UINTN)Ring->Start;
  Window = (UINTN)Ring->Size;
  if (Window > PSTORE_PMSG_QUOTA) {
    Window = PSTORE_PMSG_QUOTA;
  }

  if (!PmsgFindLastInRing (
         Ring,
         Capacity,
         Start,
         Window,
         PSTORE_PMSG_UEFI_BEGIN_LINE,
         PSTORE_PMSG_UEFI_LINE_LENGTH,
         &Marker
         ))
  {
    return;
  }

  MarkerEnd = (Marker + PSTORE_PMSG_UEFI_LINE_LENGTH) % Capacity;
  Used      = (Start + Capacity - MarkerEnd) % Capacity;
  Limit     = PSTORE_PMSG_UEFI_DATA_LIMIT;
  if (Used >= Limit) {
    return;
  }

  if (Length > (Limit - Used)) {
    Length = Limit - Used;
  }

  PmsgAppend (Data, Length);
}

VOID
EFIAPI
PstorePmsgView (
  IN CONST UINT8       *Text,
  IN UINTN              TextLength,
  OUT PSTORE_PMSG_VIEW  *View
  )
{
  UINTN  UefiAt;
  UINTN  BeforeUefi;
  UINTN  AndroidAt;
  UINTN  XnuAt;
  UINTN  FirstUefi;
  UINTN  SegmentEnd;

  ZeroMem (View, sizeof (*View));
  if ((Text == NULL) || (TextLength == 0)) {
    return;
  }

  UefiAt = FindLastBytes (
             Text,
             TextLength,
             PSTORE_PMSG_UEFI_BEGIN_LINE,
             PSTORE_PMSG_UEFI_LINE_LENGTH
             );
  if (UefiAt != (UINTN)-1) {
    View->UefiFound  = TRUE;
    View->UefiStart  = UefiAt;
    View->UefiLength = TextLength - UefiAt;
  }

  BeforeUefi = (UefiAt != (UINTN)-1) ? UefiAt : TextLength;

  AndroidAt = FindLastBytes (
                Text,
                BeforeUefi,
                PSTORE_PMSG_ANDROID_BEGIN_LINE,
                PSTORE_PMSG_ANDROID_LINE_LENGTH
                );
  if (AndroidAt != (UINTN)-1) {
    FirstUefi = FindFirstBytes (
                  Text + AndroidAt,
                  TextLength - AndroidAt,
                  PSTORE_PMSG_UEFI_BEGIN_LINE,
                  PSTORE_PMSG_UEFI_LINE_LENGTH
                  );
    SegmentEnd = (FirstUefi == (UINTN)-1) ? TextLength : AndroidAt + FirstUefi;

    View->AndroidFound  = TRUE;
    View->AndroidStart  = AndroidAt;
    View->AndroidLength = SegmentEnd - AndroidAt;
  }

  XnuAt = FindLastBytes (
            Text,
            BeforeUefi,
            PSTORE_PMSG_XNU_BANNER,
            sizeof (PSTORE_PMSG_XNU_BANNER) - 1
            );
  if (XnuAt != (UINTN)-1) {
    FirstUefi = FindFirstBytes (
                  Text + XnuAt,
                  TextLength - XnuAt,
                  PSTORE_PMSG_UEFI_BEGIN_LINE,
                  PSTORE_PMSG_UEFI_LINE_LENGTH
                  );
    SegmentEnd = (FirstUefi == (UINTN)-1) ? TextLength : XnuAt + FirstUefi;

    View->XnuFound  = TRUE;
    View->XnuStart  = XnuAt;
    View->XnuLength = SegmentEnd - XnuAt;
  }
}
