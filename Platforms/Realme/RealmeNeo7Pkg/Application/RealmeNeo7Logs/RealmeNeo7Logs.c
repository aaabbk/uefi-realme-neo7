/** @file
  Show the saved pmsg boot records without a host connection.

  pmsg-ramoops-0 is the shared DBGC ring at 0x480f0000. UEFI marks each boot
  with ==UNXNU-PMSG-UEFI-BEGIN==, marks its Android hand-off with
  ==UNXNU-PMSG-ANDROID-BEGIN==, and XNU writes its transitional console into
  the same ring until the xnu-partition Log block is qualified. The ring is
  copied before anything is printed and restored on exit, because UEFI itself
  mirrors console output into that ring.

  The page is intentionally plain UEFI text: the display driver keeps pushing
  the command-mode panel while Boot Services are alive, so this is the only
  post-ExitBootServices log path that needs neither ADB nor an external UART.

  Copyright (c) 2026, realme Neo7 UniXNU contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/PstorePmsgLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/SimpleTextIn.h>

#define DBGC_SIGNATURE          0x43474244U
#define PAGE_HEADER_SIZE        12U
#define DISPLAY_COLUMNS         100U
#define LINES_PER_PAGE          32U
#define LOG_SCAN_ESC            0x17U
#define PMSG_TAIL_BYTES         0x00010000U

STATIC UINTN        mLineCount;
STATIC BOOLEAN      mStop;
STATIC CONST CHAR16 *mTitle;

STATIC
VOID
WaitForAnyKey (
  IN CONST CHAR16  *Hint
  )
{
  EFI_INPUT_KEY  Key;
  EFI_STATUS     Status;
  UINTN          Index;

  if (gST->ConIn == NULL) {
    return;
  }

  if (Hint != NULL) {
    Print (L"\n%s\n", Hint);
  }

  gBS->Stall (300000);
  Status = gBS->WaitForEvent (1, &gST->ConIn->WaitForKey, &Index);
  if (EFI_ERROR (Status)) {
    return;
  }

  do {
    Status = gST->ConIn->ReadKeyStroke (gST->ConIn, &Key);
  } while (Status == EFI_NOT_READY);

  if (!EFI_ERROR (Status) &&
      ((Key.ScanCode == LOG_SCAN_ESC) || (Key.UnicodeChar == 0x001B)))
  {
    mStop = TRUE;
  }
}

STATIC
VOID
DrainKeys (
  VOID
  )
{
  EFI_INPUT_KEY  Key;

  if (gST->ConIn == NULL) {
    return;
  }

  while (gST->ConIn->ReadKeyStroke (gST->ConIn, &Key) == EFI_SUCCESS) {
  }
}

STATIC
BOOLEAN
PageBreak (
  VOID
  )
{
  if (mLineCount < LINES_PER_PAGE) {
    return TRUE;
  }

  WaitForAnyKey (L"-- any key: next page, ESC: menu --");
  if (mStop) {
    return FALSE;
  }

  Print (L"\f%s\n", mTitle);
  mLineCount = 1;
  return TRUE;
}

STATIC
BOOLEAN
PrintLine (
  IN CONST CHAR16  *Line
  )
{
  Print (L"%s\n", Line);
  mLineCount++;
  return PageBreak ();
}

STATIC
BOOLEAN
ReadRing (
  IN  CONST UINT8  *Zone,
  IN  UINT32       ZoneSize,
  OUT UINT8        **Text,
  OUT UINT32       *TextLength,
  OUT UINT32       *RingStart,
  OUT BOOLEAN      *RingFull
  )
{
  INT32   Start;
  INT32   Size;
  UINT32  Capacity;
  UINT32  First;
  UINT8   *Buffer;

  *Text       = NULL;
  *TextLength = 0;
  *RingStart  = 0;
  *RingFull   = FALSE;

  if ((ZoneSize <= PAGE_HEADER_SIZE) ||
      (ReadUnaligned32 ((CONST VOID *)Zone) != DBGC_SIGNATURE))
  {
    return FALSE;
  }

  Start = (INT32)ReadUnaligned32 ((CONST VOID *)(Zone + 4));
  Size  = (INT32)ReadUnaligned32 ((CONST VOID *)(Zone + 8));
  Capacity = ZoneSize - PAGE_HEADER_SIZE;

  if ((Start < 0) || (Size < 0) || ((UINT32)Size > Capacity) ||
      ((UINT32)Start > (UINT32)Size))
  {
    return FALSE;
  }

  if (Size == 0) {
    return TRUE;
  }

  if ((Size < (INT32)Capacity) && (Start != Size)) {
    return FALSE;
  }

  *RingStart = (UINT32)Start;
  *RingFull  = ((UINT32)Size == Capacity);

  Buffer = AllocatePool ((UINTN)Size);
  if (Buffer == NULL) {
    return FALSE;
  }

  if ((UINT32)Size < Capacity) {
    CopyMem (Buffer, Zone + PAGE_HEADER_SIZE, (UINTN)Size);
  } else {
    First = Capacity - (UINT32)Start;
    if (First > (UINT32)Size) {
      First = (UINT32)Size;
    }
    CopyMem (Buffer, Zone + PAGE_HEADER_SIZE + Start, First);
    if ((UINT32)Size > First) {
      CopyMem (Buffer + First, Zone + PAGE_HEADER_SIZE, (UINT32)Size - First);
    }
  }

  *Text       = Buffer;
  *TextLength = (UINT32)Size;
  return TRUE;
}

STATIC
BOOLEAN
ShowText (
  IN CONST CHAR16  *Title,
  IN CONST CHAR16  *Notice,
  IN CONST UINT8   *Text,
  IN UINT32        TextLength,
  IN CONST CHAR16  *EmptyMessage
  )
{
  CHAR16  Line[DISPLAY_COLUMNS + 1];
  UINT32  Column;
  UINT32  Index;
  UINT8   Character;
  UINTN   Spaces;

  mTitle = Title;
  mLineCount = 1;
  Print (L"\f%s\n", mTitle);

  if (Notice != NULL) {
    if (!PrintLine (Notice)) {
      return FALSE;
    }
  }

  if ((Text == NULL) || (TextLength == 0)) {
    return PrintLine (EmptyMessage);
  }

  Column = 0;
  for (Index = 0; Index < TextLength; Index++) {
    Character = Text[Index];

    if (Character == '\r') {
      continue;
    }

    if (Character == '\n') {
      Line[Column] = L'\0';
      if (!PrintLine (Line)) {
        return FALSE;
      }
      Column = 0;
      continue;
    }

    if (Character == '\t') {
      Spaces = (4 - (Column % 4)) % 4;
      while ((Spaces-- != 0) && (Column < DISPLAY_COLUMNS)) {
        Line[Column++] = L' ';
      }
    } else if ((Character >= 0x20) && (Character < 0x7F)) {
      if (Column < DISPLAY_COLUMNS) {
        Line[Column++] = (CHAR16)Character;
      }
    } else {
      if (Column < DISPLAY_COLUMNS) {
        Line[Column++] = L' ';
      }
    }

    if (Column >= DISPLAY_COLUMNS) {
      Line[Column] = L'\0';
      if (!PrintLine (Line)) {
        return FALSE;
      }
      Column = 0;
    }
  }

  if (Column != 0) {
    Line[Column] = L'\0';
    if (!PrintLine (Line)) {
      return FALSE;
    }
  }

  return TRUE;
}

EFI_STATUS
EFIAPI
RealmeNeo7LogsEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  UINT8               *PmsgCopy;
  UINT8               *PmsgText;
  UINT32              PmsgLength;
  UINT32              PmsgStart;
  BOOLEAN             PmsgFull;
  PSTORE_PMSG_VIEW    View;
  CHAR16              SectionTitle[128];
  CHAR16              PmsgNotice[192];
  CONST UINT8         *SectionText;
  UINT32              SectionLength;
  UINT32              TailLength;
  BOOLEAN             HasMore;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  PmsgCopy = NULL;
  PmsgText = NULL;
  PmsgLength = 0;
  PmsgStart = 0;
  PmsgFull = FALSE;

  /*
   * The UEFI console mirrors output into pmsg. Preserve the ring before
   * printing anything and restore it on exit, so reading the logs does not
   * destroy the records it is about to display.
   */
  PmsgCopy = AllocatePool (PSTORE_PMSG_SIZE);
  if (PmsgCopy != NULL) {
    CopyMem (PmsgCopy, (CONST VOID *)(UINTN)PSTORE_PMSG_PHYS_BASE, PSTORE_PMSG_SIZE);
  }

  DrainKeys ();

  if (PmsgCopy == NULL) {
    UnicodeSPrint (PmsgNotice, sizeof (PmsgNotice), L"pmsg snapshot allocation failed");
  } else if (!ReadRing (PmsgCopy, PSTORE_PMSG_SIZE, &PmsgText, &PmsgLength, &PmsgStart, &PmsgFull)) {
    UnicodeSPrint (
      PmsgNotice,
      sizeof (PmsgNotice),
      L"pmsg DBGC header invalid at 0x%lx",
      (UINT64)PSTORE_PMSG_PHYS_BASE
      );
  } else if (PmsgFull) {
    UnicodeSPrint (
      PmsgNotice,
      sizeof (PmsgNotice),
      L"DBGC start=0x%x size=0x%x; pmsg ring full (oldest bytes overwritten)",
      PmsgStart,
      PmsgLength
      );
  } else {
    UnicodeSPrint (
      PmsgNotice,
      sizeof (PmsgNotice),
      L"DBGC start=0x%x size=0x%x; pmsg ring not full",
      PmsgStart,
      PmsgLength
      );
  }

  ZeroMem (&View, sizeof (View));
  if ((PmsgText != NULL) && (PmsgLength != 0)) {
    PstorePmsgView (PmsgText, PmsgLength, &View);
  }

  mStop = FALSE;

  //
  // Android boot record first: it is the reason the shared pmsg ring is
  // segmented. Without the boundary, show only an explicitly unowned tail.
  //
  if ((PmsgText != NULL) && (PmsgLength != 0) && View.AndroidFound) {
    UnicodeSPrint (
      SectionTitle,
      sizeof (SectionTitle),
      L"=== Android boot log (pmsg 0x%lx) ===",
      (UINT64)PSTORE_PMSG_PHYS_BASE
      );
    SectionText   = PmsgText + View.AndroidStart;
    SectionLength = (UINT32)View.AndroidLength;
  } else {
    UnicodeSPrint (
      SectionTitle,
      sizeof (SectionTitle),
      L"=== pmsg 0x%lx unowned tail (no Android boundary) ===",
      (UINT64)PSTORE_PMSG_PHYS_BASE
      );
    if ((PmsgText != NULL) && (PmsgLength != 0)) {
      TailLength = PmsgLength;
      if (TailLength > PMSG_TAIL_BYTES) {
        TailLength = PMSG_TAIL_BYTES;
      }
      SectionText   = PmsgText + (PmsgLength - TailLength);
      SectionLength = TailLength;
    } else {
      SectionText   = NULL;
      SectionLength = 0;
    }
  }

  if (!ShowText (
         SectionTitle,
         PmsgNotice,
         SectionText,
         SectionLength,
         L"(no pmsg text)"
         ))
  {
    goto Done;
  }

  HasMore = (View.XnuFound && (View.XnuLength != 0)) ||
            (View.UefiFound && (View.UefiLength != 0));
  WaitForAnyKey (
    HasMore
      ? L"-- end of Android section; any key continues --"
      : L"-- end of logs; any key returns to menu --"
    );
  if (mStop) {
    goto Done;
  }

  if (View.XnuFound && (View.XnuLength != 0)) {
    UnicodeSPrint (
      SectionTitle,
      sizeof (SectionTitle),
      L"=== XNU console (transitional pmsg; not final) ==="
      );
    if (!ShowText (
           SectionTitle,
           PmsgNotice,
           PmsgText + View.XnuStart,
           (UINT32)View.XnuLength,
           L"(no XNU text)"
           ))
    {
      goto Done;
    }

    WaitForAnyKey (
      View.UefiFound
        ? L"-- end of XNU section; any key continues --"
        : L"-- end of logs; any key returns to menu --"
      );
    if (mStop) {
      goto Done;
    }
  }

  if (View.UefiFound && (View.UefiLength != 0)) {
    UnicodeSPrint (
      SectionTitle,
      sizeof (SectionTitle),
      L"=== UEFI log (pmsg 0x%lx) ===",
      (UINT64)PSTORE_PMSG_PHYS_BASE
      );
    if (!ShowText (
           SectionTitle,
           PmsgNotice,
           PmsgText + View.UefiStart,
           (UINT32)View.UefiLength,
           L"(no UEFI text)"
           ))
    {
      goto Done;
    }

    WaitForAnyKey (L"-- end of logs; any key returns to menu --");
  }

Done:
  if (PmsgCopy != NULL) {
    CopyMem ((VOID *)(UINTN)PSTORE_PMSG_PHYS_BASE, PmsgCopy, PSTORE_PMSG_SIZE);
    MemoryFence ();
  }

  if (PmsgText != NULL) {
    FreePool (PmsgText);
  }
  if (PmsgCopy != NULL) {
    FreePool (PmsgCopy);
  }

  return EFI_SUCCESS;
}
