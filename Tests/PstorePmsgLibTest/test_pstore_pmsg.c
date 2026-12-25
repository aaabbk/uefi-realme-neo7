#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Library/PstorePmsgLib.h>

typedef struct {
  UINT32  Signature;
  INT32   Start;
  INT32   Size;
  UINT8   Data[];
} TEST_RING;

#define DBGC_SIGNATURE  0x43474244U
#define CAPACITY        (PSTORE_PMSG_SIZE - sizeof (TEST_RING))

UINT8  gPstorePmsgTestRing[PSTORE_PMSG_SIZE];

STATIC
VOID
Fail (
  IN CONST CHAR8  *Expression,
  IN UINTN         Line
  )
{
  fprintf (stderr, "test_pstore_pmsg.c:%zu: assertion failed: %s\n", Line, Expression);
  exit (1);
}

#define CHECK(Expression) \
  do { \
    if (!(Expression)) { \
      Fail (#Expression, __LINE__); \
    } \
  } while (0)

STATIC
TEST_RING *
Ring (
  VOID
  )
{
  return (TEST_RING *)(VOID *)gPstorePmsgTestRing;
}

STATIC
VOID
ResetInvalid (
  VOID
  )
{
  memset (gPstorePmsgTestRing, 0xA5, sizeof (gPstorePmsgTestRing));
  Ring ()->Signature = 0;
  Ring ()->Start = 0;
  Ring ()->Size = 0;
}

STATIC
VOID
ResetEmpty (
  VOID
  )
{
  memset (gPstorePmsgTestRing, 0x5A, sizeof (gPstorePmsgTestRing));
  Ring ()->Signature = DBGC_SIGNATURE;
  Ring ()->Start = 0;
  Ring ()->Size = 0;
}

STATIC
VOID
TestInvalidHeaderInitializesWithoutClearing (
  VOID
  )
{
  ResetInvalid ();
  PstorePmsgBegin ();

  CHECK (Ring ()->Signature == DBGC_SIGNATURE);
  CHECK (Ring ()->Start == (INT32)PSTORE_PMSG_UEFI_LINE_LENGTH);
  CHECK (Ring ()->Size == (INT32)PSTORE_PMSG_UEFI_LINE_LENGTH);
  CHECK (memcmp (Ring ()->Data, PSTORE_PMSG_UEFI_BEGIN_LINE,
                 PSTORE_PMSG_UEFI_LINE_LENGTH) == 0);
  CHECK (Ring ()->Data[0x2000] == 0xA5);
}

STATIC
VOID
TestValidEmptyHeaderAppends (
  VOID
  )
{
  ResetEmpty ();
  PstorePmsgBegin ();

  CHECK (Ring ()->Signature == DBGC_SIGNATURE);
  CHECK (Ring ()->Start == (INT32)PSTORE_PMSG_UEFI_LINE_LENGTH);
  CHECK (Ring ()->Size == (INT32)PSTORE_PMSG_UEFI_LINE_LENGTH);
  CHECK (Ring ()->Data[0x2000] == 0x5A);
}

STATIC
VOID
TestValidNonEmptyHeaderPreservesOldSegment (
  VOID
  )
{
  static const CHAR8  Old[] = "old-android-segment\n";
  UINTN               OldLength = sizeof (Old) - 1;

  memset (gPstorePmsgTestRing, 0x33, sizeof (gPstorePmsgTestRing));
  Ring ()->Signature = DBGC_SIGNATURE;
  Ring ()->Start = (INT32)OldLength;
  Ring ()->Size = (INT32)OldLength;
  memcpy (Ring ()->Data, Old, OldLength);

  PstorePmsgBegin ();

  CHECK (Ring ()->Start == (INT32)(OldLength + PSTORE_PMSG_UEFI_LINE_LENGTH));
  CHECK (Ring ()->Size == (INT32)(OldLength + PSTORE_PMSG_UEFI_LINE_LENGTH));
  CHECK (memcmp (Ring ()->Data, Old, OldLength) == 0);
  CHECK (memcmp (Ring ()->Data + OldLength, PSTORE_PMSG_UEFI_BEGIN_LINE,
                 PSTORE_PMSG_UEFI_LINE_LENGTH) == 0);
}

STATIC
VOID
TestQuotaAndReservedAndroidMarker (
  VOID
  )
{
  UINT8  *Payload;
  UINTN  ExpectedMarkerAt;
  UINTN  ExpectedTotal;

  Payload = malloc (PSTORE_PMSG_SIZE);
  CHECK (Payload != NULL);
  memset (Payload, 'A', PSTORE_PMSG_SIZE);

  ResetEmpty ();
  PstorePmsgBegin ();
  PstorePmsgWrite (Payload, PSTORE_PMSG_SIZE);

  ExpectedMarkerAt = PSTORE_PMSG_UEFI_LINE_LENGTH + PSTORE_PMSG_UEFI_DATA_LIMIT;
  ExpectedTotal = ExpectedMarkerAt + PSTORE_PMSG_ANDROID_LINE_LENGTH;
  CHECK (ExpectedTotal == PSTORE_PMSG_QUOTA);
  CHECK (Ring ()->Start == (INT32)ExpectedMarkerAt);
  CHECK (Ring ()->Size == (INT32)ExpectedMarkerAt);

  PstorePmsgWrite ((CONST UINT8 *)"tail", 4);
  CHECK (Ring ()->Start == (INT32)ExpectedMarkerAt);

  PstorePmsgAndroidBegin ();
  CHECK (Ring ()->Start == (INT32)ExpectedTotal);
  CHECK (memcmp (Ring ()->Data + ExpectedMarkerAt, PSTORE_PMSG_ANDROID_BEGIN_LINE,
                 PSTORE_PMSG_ANDROID_LINE_LENGTH) == 0);

  free (Payload);
}

STATIC
VOID
TestWrapKeepsQuotaAndOldBytes (
  VOID
  )
{
  UINT8  *Payload;
  UINTN  StartBeforeWrap;
  UINTN  AfterMarker;
  UINTN  Expected;

  Payload = malloc (PSTORE_PMSG_SIZE);
  CHECK (Payload != NULL);
  memset (Payload, 'B', PSTORE_PMSG_SIZE);

  memset (gPstorePmsgTestRing, 0x42, sizeof (gPstorePmsgTestRing));
  StartBeforeWrap = CAPACITY - 5;
  Ring ()->Signature = DBGC_SIGNATURE;
  Ring ()->Start = (INT32)StartBeforeWrap;
  Ring ()->Size = (INT32)CAPACITY;

  PstorePmsgBegin ();
  AfterMarker = (StartBeforeWrap + PSTORE_PMSG_UEFI_LINE_LENGTH) % CAPACITY;
  CHECK (Ring ()->Start == (INT32)AfterMarker);
  CHECK (Ring ()->Size == (INT32)CAPACITY);

  PstorePmsgWrite (Payload, PSTORE_PMSG_SIZE);
  Expected = (AfterMarker + PSTORE_PMSG_UEFI_DATA_LIMIT) % CAPACITY;
  CHECK (Ring ()->Start == (INT32)Expected);
  CHECK (Ring ()->Size == (INT32)CAPACITY);

  PstorePmsgAndroidBegin ();
  Expected = (Expected + PSTORE_PMSG_ANDROID_LINE_LENGTH) % CAPACITY;
  CHECK (Ring ()->Start == (INT32)Expected);
  CHECK (Ring ()->Size == (INT32)CAPACITY);

  //
  // The marker started close to the end of the ring, so its reserved bytes
  // wrapped. Bytes away from this short segment must still hold old data.
  //
  CHECK (Ring ()->Data[0x40000] == 0x42);

  free (Payload);
}

STATIC
VOID
TestViewAndroidAndUefi (
  VOID
  )
{
  CHAR8           Text[512];
  UINTN           Length;
  UINTN           UefiAt;
  UINTN           AndroidAt;
  PSTORE_PMSG_VIEW View;

  Length = (UINTN)snprintf (
                   Text,
                   sizeof (Text),
                   "ignored-prefix\n%sandroid-boot\n%suefi-current\n",
                   PSTORE_PMSG_ANDROID_BEGIN_LINE,
                   PSTORE_PMSG_UEFI_BEGIN_LINE
                   );
  AndroidAt = (UINTN)(strstr (Text, PSTORE_PMSG_ANDROID_BEGIN_LINE) - Text);
  UefiAt = (UINTN)(strstr (Text, PSTORE_PMSG_UEFI_BEGIN_LINE) - Text);

  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (View.AndroidFound);
  CHECK (View.AndroidStart == AndroidAt);
  CHECK (View.AndroidLength == UefiAt - AndroidAt);
  CHECK (View.UefiFound);
  CHECK (View.UefiStart == UefiAt);
  CHECK (View.UefiLength == Length - UefiAt);
  CHECK (!View.XnuFound);
}

STATIC
VOID
TestViewAndroidEndsAtFirstUefiBoundary (
  VOID
  )
{
  CHAR8           Text[512];
  UINTN           Length;
  UINTN           FirstUefi;
  UINTN           AndroidAt;
  PSTORE_PMSG_VIEW View;

  Length = (UINTN)snprintf (
                   Text,
                   sizeof (Text),
                   "%sandroid\n%solder-uefi\n%snewer-uefi\n",
                   PSTORE_PMSG_ANDROID_BEGIN_LINE,
                   PSTORE_PMSG_UEFI_BEGIN_LINE,
                   PSTORE_PMSG_UEFI_BEGIN_LINE
                   );
  AndroidAt = (UINTN)(strstr (Text, PSTORE_PMSG_ANDROID_BEGIN_LINE) - Text);
  FirstUefi = (UINTN)(strstr (Text, PSTORE_PMSG_UEFI_BEGIN_LINE) - Text);

  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (View.AndroidFound);
  CHECK (View.AndroidStart == AndroidAt);
  CHECK (View.AndroidLength == FirstUefi - AndroidAt);
  CHECK (View.UefiFound);
  CHECK (View.UefiLength == Length - View.UefiStart);
}

STATIC
VOID
TestViewXnuAndUefi (
  VOID
  )
{
  CHAR8           Text[512];
  UINTN           Length;
  UINTN           BannerAt;
  UINTN           LastUefi;
  PSTORE_PMSG_VIEW View;

  Length = (UINTN)snprintf (
                   Text,
                   sizeof (Text),
                   "%sfirst-uefi\n%s\nxnu-log\n%ssecond-uefi\n",
                   PSTORE_PMSG_UEFI_BEGIN_LINE,
                   PSTORE_PMSG_XNU_BANNER,
                   PSTORE_PMSG_UEFI_BEGIN_LINE
                   );
  BannerAt = (UINTN)(strstr (Text, PSTORE_PMSG_XNU_BANNER) - Text);
  LastUefi = (UINTN)(strstr (Text + BannerAt, PSTORE_PMSG_UEFI_BEGIN_LINE) - Text);

  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (!View.AndroidFound);
  CHECK (View.XnuFound);
  CHECK (View.XnuStart == BannerAt);
  CHECK (View.XnuLength == LastUefi - BannerAt);
  CHECK (View.UefiFound);
  CHECK (View.UefiStart == LastUefi);
  CHECK (View.UefiLength == Length - LastUefi);
}

STATIC
VOID
TestViewDoesNotUseBannerAfterCurrentUefi (
  VOID
  )
{
  CHAR8           Text[512];
  UINTN           Length;
  PSTORE_PMSG_VIEW View;

  Length = (UINTN)snprintf (
                   Text,
                   sizeof (Text),
                   "%scurrent-uefi\n%s\n",
                   PSTORE_PMSG_UEFI_BEGIN_LINE,
                   PSTORE_PMSG_XNU_BANNER
                   );
  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (View.UefiFound);
  CHECK (!View.XnuFound);
  CHECK (!View.AndroidFound);
}

STATIC
VOID
TestViewNoBoundaryOrWithoutUefi (
  VOID
  )
{
  CHAR8           Text[256];
  UINTN           Length;
  PSTORE_PMSG_VIEW View;

  Length = (UINTN)snprintf (Text, sizeof (Text), "plain unowned pmsg text\n");
  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (!View.AndroidFound);
  CHECK (!View.XnuFound);
  CHECK (!View.UefiFound);

  Length = (UINTN)snprintf (
                   Text,
                   sizeof (Text),
                   "%sandroid-without-next-uefi\n",
                   PSTORE_PMSG_ANDROID_BEGIN_LINE
                   );
  PstorePmsgView ((CONST UINT8 *)Text, Length, &View);
  CHECK (View.AndroidFound);
  CHECK (!View.UefiFound);
  CHECK (View.AndroidLength == Length);
}

int
main (
  VOID
  )
{
  TestInvalidHeaderInitializesWithoutClearing ();
  TestValidEmptyHeaderAppends ();
  TestValidNonEmptyHeaderPreservesOldSegment ();
  TestQuotaAndReservedAndroidMarker ();
  TestWrapKeepsQuotaAndOldBytes ();
  TestViewAndroidAndUefi ();
  TestViewAndroidEndsAtFirstUefiBoundary ();
  TestViewXnuAndUefi ();
  TestViewDoesNotUseBannerAfterCurrentUefi ();
  TestViewNoBoundaryOrWithoutUefi ();

  puts ("PstorePmsgLib host tests: OK");
  return 0;
}
