// SPDX-License-Identifier: BSD-2-Clause-Patent
//
// realme Neo7 (RMX5060 / RE6022L1) key routes, taken from the device tree and the
// verified LK input code (YukinoXNU devices/realme/RE6022L1/input/input.c):
//   - volume-down: GPIO pin 11, GPIO mode, DIN0 bit 11, active low;
//   - volume-up:   MT6363 TOPSTATUS (0x1e) bit 3, active low;
//   - power:       MT6363 TOPSTATUS (0x1e) bit 1, active low.
// LK observed TOPSTATUS 0x1a -> 0x12 while a side key is held and documents that
// bit 0 is not a key line. The PMIF quick software interface is the same block
// the LK driver uses (0x880 command window, 0x8a4 start, 0x8a8 state).
//
#include <Uefi.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/KeypadDeviceLib.h>
#include <Library/MemoryMapHelperLib.h>
#include <Library/TimerLib.h>

STATIC EFI_MEMORY_REGION_DESCRIPTOR mGpio, mPmif;
STATIC BOOLEAN mPmicReady;
STATIC BOOLEAN mUpDown, mDownDown, mPowerDown;
#define KEY_PMIC_TOPSTATUS 0x1e

STATIC BOOLEAN PmicWait (UINT32 State) {
  for (UINTN Us = 0; Us < 10000; ++Us) {
    if (((MmioRead32 (mPmif.Address + 0x8A8) >> 1) & 7) == State) return TRUE;
    MicroSecondDelay (1);
  }
  return FALSE;
}

STATIC BOOLEAN PmicRead (UINT16 Reg, UINT8 *Value) {
  if (!PmicWait (0)) return FALSE;
  MmioWrite32 (mPmif.Address + 0x880, (3U << 30) | (4U << 24) | Reg);
  if (!PmicWait (6)) return FALSE;
  *Value = (UINT8)MmioRead32 (mPmif.Address + 0x894);
  MmioWrite32 (mPmif.Address + 0x8A4, 1);
  return TRUE;
}

STATIC VOID PushKey (KEYPAD_RETURN_API *Api, UINT16 Scan, CHAR16 Unicode, const CHAR8 *Tag) {
  EFI_KEY_DATA Key;
  ZeroMem (&Key, sizeof (Key));
  Key.Key.ScanCode = Scan;
  Key.Key.UnicodeChar = Unicode;
  Api->PushEfikeyBufTail (Api, &Key);
  DEBUG ((DEBUG_ERROR, "REALMENEO7-KEY: %a scan=%x char=%x\n", Tag, Scan, Unicode));
}

RETURN_STATUS EFIAPI KeypadDeviceConstructor (VOID) {
  EFI_STATUS Status;
  UINT8 Value;
  Status = LocateMemoryRegionByName ("Pinctrl", &mGpio);
  if (EFI_ERROR (Status)) return RETURN_NOT_FOUND;
  Status = LocateMemoryRegionByName ("PMIF", &mPmif);
  if (!EFI_ERROR (Status) && PmicRead (KEY_PMIC_TOPSTATUS, &Value)) {
    mPmicReady = TRUE;
    DEBUG ((DEBUG_ERROR, "REALMENEO7-KEY: TOPSTATUS=0x%02x\n", Value));
  }
  DEBUG ((DEBUG_ERROR, "REALMENEO7-KEY: GPIO11 DIN=0x%08x PMIC ready=%u\n",
          MmioRead32 (mGpio.Address + 0x200), mPmicReady));
  return RETURN_SUCCESS;
}

EFI_STATUS EFIAPI KeypadDeviceReset (KEYPAD_DEVICE_PROTOCOL *This) {
  mUpDown = FALSE;
  mDownDown = FALSE;
  mPowerDown = FALSE;
  return EFI_SUCCESS;
}

EFI_STATUS KeypadDeviceGetKeys (KEYPAD_DEVICE_PROTOCOL *This, KEYPAD_RETURN_API *Api, UINT64 Delta) {
  UINT8 Status;
  BOOLEAN Down = (MmioRead32 (mGpio.Address + 0x200) & BIT11) == 0;
  BOOLEAN Up = FALSE;
  BOOLEAN Power = FALSE;

  if (Down && !mDownDown) PushKey (Api, SCAN_DOWN, CHAR_NULL, "down");
  mDownDown = Down;

  if (mPmicReady && PmicRead (KEY_PMIC_TOPSTATUS, &Status)) {
    /* Active-low key lines; bit 0 is not a key on this board. */
    Up = (Status & 0x08) == 0;
    Power = (Status & 0x02) == 0;
  }
  if (Up && !mUpDown) PushKey (Api, SCAN_UP, CHAR_NULL, "up");
  mUpDown = Up;
  if (Power && !mPowerDown) PushKey (Api, SCAN_NULL, CHAR_CARRIAGE_RETURN, "power");
  mPowerDown = Power;
  return EFI_SUCCESS;
}
