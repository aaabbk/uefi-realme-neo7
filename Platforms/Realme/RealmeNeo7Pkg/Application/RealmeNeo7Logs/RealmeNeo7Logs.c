/** @file
  Show the saved XNU and Android kernel logs without a host connection.

  XNU writes its console into the existing pmsg DBGC ring at 0x480f0000, which
  the UEFI FrameBufferSerialPortLib already owns.  The Android kernel console
  is a separate ramoops zone and is not overwritten by this application; the
  application only reads it.  The pmsg ring is copied before anything is
  printed and restored on exit, because UEFI itself mirrors every character it
  prints into that ring.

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
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/SimpleTextIn.h>

#define PSTORE_BASE             0x48090000ULL
#define PSTORE_PMSG_BASE        (PSTORE_BASE + 0x00060000ULL)
#define PSTORE_PMSG_SIZE        0x00080000U
#define PSTORE_CONSOLE_SIZE     0x00040000U
#define PSTORE_CONSOLE_FALLBACK (PSTORE_BASE + 0x0001F000ULL)

#define DBGC_SIGNATURE          0x43474244U
#define PAGE_HEADER_SIZE        12U
#define DISPLAY_COLUMNS         100U
#define LINES_PER_PAGE          32U
#define LOG_SCAN_ESC            0x17U
#define PMSG_TAIL_BYTES         0x00010000U

STATIC CONST CHAR8  mXnuBanner[] = "REALME NEO7 XNU boot (UniXNU ramoops)";
STATIC CONST CHAR8  mUefiMarker[] = "K70U_UEFI_PSTORE_BEGIN";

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
  OUT UINT32       *TextLength
  )
{
  INT32   Start;
  INT32   Size;
  UINT32  Capacity;
  UINT32  First;
  UINT8   *Buffer;

  *Text = NULL;
  *TextLength = 0;

  if ((ZoneSize <= PAGE_HEADER_SIZE) ||
      (ReadUnaligned32 ((CONST VOID *)Zone) != DBGC_SIGNATURE))
  {
    return FALSE;
  }

  Start = (INT32)ReadUnaligned32 ((CONST VOID *)(Zone + 4));
  Size = (INT32)ReadUnaligned32 ((CONST VOID *)(Zone + 8));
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

  *Text = Buffer;
  *TextLength = (UINT32)Size;
  return TRUE;
}

STATIC
UINTN
FindLastBytes (
  IN CONST UINT8  *Data,
  IN UINTN        DataLength,
  IN CONST CHAR8  *Needle,
  IN UINTN        NeedleLength
  )
{
  UINTN  Index;
  UINTN  Last;

  Last = (UINTN)-1;
  if (DataLength < NeedleLength) {
    return Last;
  }

  for (Index = 0; Index + NeedleLength <= DataLength; Index++) {
    if (CompareMem (Data + Index, Needle, NeedleLength) == 0) {
      Last = Index;
    }
  }

  return Last;
}

STATIC
UINTN
FindFirstBytes (
  IN CONST UINT8  *Data,
  IN UINTN        DataLength,
  IN CONST CHAR8  *Needle,
  IN UINTN        NeedleLength
  )
{
  UINTN  Index;

  if (DataLength < NeedleLength) {
    return (UINTN)-1;
  }

  for (Index = 0; Index + NeedleLength <= DataLength; Index++) {
    if (CompareMem (Data + Index, Needle, NeedleLength) == 0) {
      return Index;
    }
  }

  return (UINTN)-1;
}

STATIC
BOOLEAN
ShowText (
  IN CONST CHAR16  *Title,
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

STATIC
BOOLEAN
IsPlausibleConsoleZone (
  IN UINT64  Base,
  OUT UINT32 *Size
  )
{
  INT32  Start;

  if (ReadUnaligned32 ((CONST VOID *)(UINTN)Base) != DBGC_SIGNATURE) {
    return FALSE;
  }

  Start = (INT32)ReadUnaligned32 ((CONST VOID *)(UINTN)(Base + 4));
  *Size = (UINT32)ReadUnaligned32 ((CONST VOID *)(UINTN)(Base + 8));
  if ((Start < 0) || ((UINT32)Start > *Size) ||
      (*Size > (PSTORE_CONSOLE_SIZE - PAGE_HEADER_SIZE)))
  {
    return FALSE;
  }

  return TRUE;
}

STATIC
UINT64
FindAndroidConsole (
  OUT UINT8   **Text,
  OUT UINT32  *TextLength
  )
{
  UINT64  Address;
  UINT64  Best;
  UINT32  BestSize;
  UINT32  Size;

  Best = 0;
  BestSize = 0;

  for (Address = PSTORE_BASE;
       Address + PSTORE_CONSOLE_SIZE <= PSTORE_PMSG_BASE;
       Address += 0x1000)
  {
    if (!IsPlausibleConsoleZone (Address, &Size) || (Size <= 0x1000)) {
      continue;
    }

    if (Size > BestSize) {
      Best = Address;
      BestSize = Size;
    }
  }

  if ((Best == 0) &&
      IsPlausibleConsoleZone (PSTORE_CONSOLE_FALLBACK, &Size))
  {
    Best = PSTORE_CONSOLE_FALLBACK;
  }

  if (Best == 0) {
    *Text = NULL;
    *TextLength = 0;
    return 0;
  }

  if (!ReadRing ((CONST UINT8 *)(UINTN)Best, PSTORE_CONSOLE_SIZE, Text, TextLength)) {
    *Text = NULL;
    *TextLength = 0;
    return 0;
  }

  return Best;
}

EFI_STATUS
EFIAPI
RealmeNeo7LogsEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  UINT8       *PmsgCopy;
  UINT8       *PmsgText;
  UINT8       *XnuText;
  UINT8       *AndroidText;
  UINT32      PmsgLength;
  UINT32      XnuLength;
  UINT32      AndroidLength;
  UINT64      AndroidBase;
  UINTN       BannerAt;
  UINTN       MarkerAt;
  BOOLEAN     XnuFound;
  CHAR16      XnuTitle[96];
  CHAR16      AndroidTitle[96];

  (VOID)ImageHandle;
  (VOID)SystemTable;

  PmsgCopy = NULL;
  PmsgText = NULL;
  XnuText = NULL;
  AndroidText = NULL;
  PmsgLength = 0;
  XnuLength = 0;
  AndroidLength = 0;
  AndroidBase = 0;
  XnuFound = FALSE;

  /*
   * The UEFI console mirrors every character it prints into pmsg.  Preserve
   * the ring before printing anything and restore it on exit, so reading the
   * logs does not destroy the XNU record it is about to display.
   */
  PmsgCopy = AllocatePool (PSTORE_PMSG_SIZE);
  if (PmsgCopy != NULL) {
    CopyMem (PmsgCopy, (CONST VOID *)(UINTN)PSTORE_PMSG_BASE, PSTORE_PMSG_SIZE);
  }

  DrainKeys ();

  if (PmsgCopy != NULL) {
    if (ReadRing (PmsgCopy, PSTORE_PMSG_SIZE, &PmsgText, &PmsgLength) &&
        (PmsgLength != 0))
    {
      BannerAt = FindLastBytes (
                   PmsgText,
                   PmsgLength,
                   mXnuBanner,
                   sizeof (mXnuBanner) - 1
                   );
      if (BannerAt != (UINTN)-1) {
        MarkerAt = FindFirstBytes (
                     PmsgText + BannerAt,
                     PmsgLength - BannerAt,
                     mUefiMarker,
                     sizeof (mUefiMarker) - 1
                     );
        XnuText = PmsgText + BannerAt;
        XnuLength = (MarkerAt == (UINTN)-1)
                    ? (PmsgLength - (UINT32)BannerAt)
                    : (UINT32)MarkerAt;
        XnuFound = TRUE;
      }
    }

    /*
     * A long-running or verbose XNU boot can wrap the 512 KiB ring and
     * overwrite the banner.  Keep the newest 64 KiB even then: the tail still
     * identifies how far the kernel got, while the banner-only filter would
     * wrongly report that XNU never started.
     */
    if (!XnuFound && (PmsgLength != 0)) {
      if (PmsgLength > PMSG_TAIL_BYTES) {
        XnuText = PmsgText + PmsgLength - PMSG_TAIL_BYTES;
        XnuLength = PMSG_TAIL_BYTES;
      } else {
        XnuText = PmsgText;
        XnuLength = PmsgLength;
      }
    }
  }

  AndroidBase = FindAndroidConsole (&AndroidText, &AndroidLength);

  if (XnuFound) {
    UnicodeSPrint (
      XnuTitle,
      sizeof (XnuTitle),
      L"=== XNU console (pmsg 0x%lx) ===",
      (UINT64)PSTORE_PMSG_BASE
      );
  } else if (XnuLength != 0) {
    UnicodeSPrint (
      XnuTitle,
      sizeof (XnuTitle),
      L"=== pmsg 0x%lx tail (no XNU banner) ===",
      (UINT64)PSTORE_PMSG_BASE
      );
  } else {
    UnicodeSPrint (
      XnuTitle,
      sizeof (XnuTitle),
      L"=== XNU console (pmsg 0x%lx) ===",
      (UINT64)PSTORE_PMSG_BASE
      );
  }
  if (AndroidBase != 0) {
    UnicodeSPrint (
      AndroidTitle,
      sizeof (AndroidTitle),
      L"=== Android kernel console (ramoops 0x%lx) ===",
      AndroidBase
      );
  } else {
    UnicodeSPrint (
      AndroidTitle,
      sizeof (AndroidTitle),
      L"=== Android kernel console (ramoops not found) ==="
      );
  }

  mStop = FALSE;

  if (XnuLength != 0) {
    if (!ShowText (XnuTitle, XnuText, XnuLength,
                   L"(no pmsg text)"))
    {
      goto Done;
    }
  } else {
    if (!ShowText (XnuTitle, NULL, 0,
                   L"(no XNU banner in pmsg: XNU did not reach its ramoops init)"))
    {
      goto Done;
    }
  }

  if (!mStop) {
    WaitForAnyKey (L"-- end of XNU section; any key continues --");
  }

  if (!mStop) {
    if (!ShowText (AndroidTitle, AndroidText, AndroidLength,
                   L"(no Android kernel console data)"))
    {
      goto Done;
    }
  }

  if (!mStop) {
    WaitForAnyKey (L"-- end of logs; any key returns to menu --");
  }

Done:
  if (PmsgCopy != NULL) {
    CopyMem ((VOID *)(UINTN)PSTORE_PMSG_BASE, PmsgCopy, PSTORE_PMSG_SIZE);
    MemoryFence ();
  }

  if (AndroidText != NULL) {
    FreePool (AndroidText);
  }
  if (PmsgText != NULL) {
    FreePool (PmsgText);
  }
  if (PmsgCopy != NULL) {
    FreePool (PmsgCopy);
  }

  return EFI_SUCCESS;
}
