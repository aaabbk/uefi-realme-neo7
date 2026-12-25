/** @file
  Chainload the stock Android kernel on the realme Neo7 (MT6989).

  The Android arm64 Image is carried in the UniXNU payload and the Android
  initrd plus the live device tree are the pair ABL placed before starting
  this firmware. This path deliberately does not touch UFS: it reproduces the
  working YukinoXNU LK hand-off in UEFI, including the MT6989 ATF entry SMC.

  Copyright (c) 2026, realme Neo7 UniXNU contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Pi/PiBootMode.h>
#include <Pi/PiHob.h>
#include <Guid/FileInfo.h>
#include <Guid/Fdt.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/FdtLib.h>
#include <Library/HobLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PstorePmsgLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>

extern EFI_GUID  gSiliciumEntryArgHobGuid;

#define ANDROID_KERNEL_FILE   L"\\EFI\\UniXNU\\Payloads\\android.kernel"
#define ANDROID_LOAD_ADDRESS  0x40000000ULL
#define ANDROID_STAGE_ADDRESS 0x45280000ULL
#define ANDROID_STAGE_BYTES   0x02400000ULL
#define ANDROID_SMC_ID        0xC2000115ULL

VOID
AndroidHandoff (
  IN UINT64  Fdt,
  IN UINT64  Entry
  );

STATIC
UINT64
ReadBeCell (
  IN CONST VOID  *Value,
  IN INT32       Length
  )
{
  if (Length == 4) {
    return SwapBytes32 (ReadUnaligned32 ((CONST UINT32 *)Value));
  }

  if (Length == 8) {
    return SwapBytes64 (ReadUnaligned64 ((CONST UINT64 *)Value));
  }

  return 0;
}

STATIC
BOOLEAN
RangeOverlaps (
  IN UINT64  Start,
  IN UINT64  Size,
  IN UINT64  OtherStart,
  IN UINT64  OtherSize
  )
{
  if ((Size == 0) || (OtherSize == 0)) {
    return FALSE;
  }

  if ((Start > MAX_UINT64 - Size) || (OtherStart > MAX_UINT64 - OtherSize)) {
    return TRUE;
  }

  return (Start < OtherStart + OtherSize) && (OtherStart < Start + Size);
}

STATIC
EFI_STATUS
FindAndroidFdt (
  OUT UINT64  *FdtAddress,
  OUT UINT64  *FdtBytes,
  OUT UINT64  *InitrdStart,
  OUT UINT64  *InitrdEnd
  )
{
  EFI_STATUS   Status;
  VOID         *Fdt;
  VOID         *Hob;
  UINT64       Dtb;
  INT32        Chosen;
  INT32        StartLength;
  INT32        EndLength;
  CONST VOID   *StartProp;
  CONST VOID   *EndProp;
  UINT32       Size;

  //
  // This platform publishes the live FDT as the SEC entry argument HOB
  // (SiliciumPkg/Sec/Sec.c), not as a UEFI configuration table. Prefer the
  // HOB that the display driver also consumes, and keep the configuration
  // table only as a fallback for firmware revisions that install it.
  //
  Fdt = NULL;
  Hob = GetFirstGuidHob (&gSiliciumEntryArgHobGuid);
  if ((Hob != NULL) && (GET_GUID_HOB_DATA_SIZE (Hob) >= sizeof (Dtb))) {
    Dtb = *(UINT64 *)GET_GUID_HOB_DATA (Hob);
    Fdt = (VOID *)(UINTN)Dtb;
  }

  if ((Fdt == NULL) || (FdtCheckHeader (Fdt) != 0)) {
    Status = EfiGetSystemConfigurationTable (&gFdtTableGuid, &Fdt);
    if (EFI_ERROR (Status) || (Fdt == NULL)) {
      return EFI_NOT_FOUND;
    }
  }

  if (FdtCheckHeader (Fdt) != 0) {
    return EFI_COMPROMISED_DATA;
  }

  Size = SwapBytes32 (ReadUnaligned32 ((CONST UINT8 *)Fdt + 4));
  if (Size < 40) {
    return EFI_COMPROMISED_DATA;
  }

  Chosen = FdtPathOffset (Fdt, "/chosen");
  if (Chosen < 0) {
    return EFI_NOT_FOUND;
  }

  StartProp = FdtGetProp (Fdt, Chosen, "linux,initrd-start", &StartLength);
  EndProp   = FdtGetProp (Fdt, Chosen, "linux,initrd-end", &EndLength);
  if ((StartProp == NULL) || (EndProp == NULL) ||
      ((StartLength != 4) && (StartLength != 8)) ||
      ((EndLength != 4) && (EndLength != 8)))
  {
    return EFI_NOT_FOUND;
  }

  *FdtAddress  = (UINT64)(UINTN)Fdt;
  *FdtBytes    = Size;
  *InitrdStart = ReadBeCell (StartProp, StartLength);
  *InitrdEnd   = ReadBeCell (EndProp, EndLength);
  if ((*InitrdStart == 0) || (*InitrdEnd <= *InitrdStart)) {
    return EFI_COMPROMISED_DATA;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
ReadAndroidKernel (
  OUT UINTN  *FileSize
  )
{
  EFI_STATUS                        Status;
  EFI_HANDLE                        *Handles;
  UINTN                             HandleCount;
  UINTN                             Index;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL   *Fs;
  EFI_FILE_PROTOCOL                 *Root;
  EFI_FILE_PROTOCOL                 *File;
  EFI_FILE_INFO                     *Info;
  UINTN                             InfoSize;
  UINTN                             ReadSize;

  *FileSize = 0;
  Handles   = NULL;
  Status    = gBS->LocateHandleBuffer (
                     ByProtocol,
                     &gEfiSimpleFileSystemProtocolGuid,
                     NULL,
                     &HandleCount,
                     &Handles
                     );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = EFI_NOT_FOUND;
  for (Index = 0; Index < HandleCount; Index++) {
    Fs = NULL;
    if (EFI_ERROR (gBS->HandleProtocol (Handles[Index], &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs))) {
      continue;
    }

    Root = NULL;
    if (EFI_ERROR (Fs->OpenVolume (Fs, &Root))) {
      continue;
    }

    File = NULL;
    Status = Root->Open (Root, &File, ANDROID_KERNEL_FILE, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR (Status)) {
      Root->Close (Root);
      continue;
    }

    Info     = NULL;
    InfoSize = 0;
    Status   = File->GetInfo (File, &gEfiFileInfoGuid, &InfoSize, NULL);
    if (Status != EFI_BUFFER_TOO_SMALL) {
      File->Close (File);
      Root->Close (Root);
      continue;
    }

    Info = AllocatePool (InfoSize);
    if (Info == NULL) {
      Status = EFI_OUT_OF_RESOURCES;
      File->Close (File);
      Root->Close (Root);
      break;
    }

    Status = File->GetInfo (File, &gEfiFileInfoGuid, &InfoSize, Info);
    if (!EFI_ERROR (Status) &&
        ((Info->Attribute & EFI_FILE_DIRECTORY) != 0 || Info->FileSize == 0))
    {
      Status = EFI_UNSUPPORTED;
    }

    if (!EFI_ERROR (Status) && (Info->FileSize > ANDROID_STAGE_BYTES)) {
      Status = EFI_BAD_BUFFER_SIZE;
    }

    if (!EFI_ERROR (Status)) {
      ReadSize = (UINTN)Info->FileSize;
      Status   = File->Read (File, &ReadSize, (VOID *)(UINTN)ANDROID_STAGE_ADDRESS);
      if (!EFI_ERROR (Status) && (ReadSize != (UINTN)Info->FileSize)) {
        Status = EFI_DEVICE_ERROR;
      }

      if (!EFI_ERROR (Status)) {
        *FileSize = ReadSize;
      }
    }

    FreePool (Info);
    File->Close (File);
    Root->Close (Root);
    if (!EFI_ERROR (Status)) {
      break;
    }
  }

  if (Handles != NULL) {
    FreePool (Handles);
  }

  return Status;
}

STATIC
EFI_STATUS
ValidateAndroidImage (
  IN  UINTN   FileSize,
  OUT UINT64  *ImageSize
  )
{
  CONST UINT8  *Image;
  UINT64       Size;

  Image = (CONST UINT8 *)(UINTN)ANDROID_STAGE_ADDRESS;
  if (FileSize < 64) {
    return EFI_UNSUPPORTED;
  }

  if (ReadUnaligned64 ((CONST UINT64 *)(Image + 8)) != 0) {
    return EFI_UNSUPPORTED;
  }

  if (ReadUnaligned32 ((CONST UINT32 *)(Image + 56)) != 0x644d5241U) {
    return EFI_UNSUPPORTED;
  }

  if (((ReadUnaligned32 ((CONST UINT32 *)Image) & 0xfc000000U) != 0x14000000U) &&
      ((ReadUnaligned32 ((CONST UINT32 *)(Image + 4)) & 0xfc000000U) != 0x14000000U))
  {
    return EFI_UNSUPPORTED;
  }

  Size = ReadUnaligned64 ((CONST UINT64 *)(Image + 16));
  if ((Size < FileSize) || (Size > ANDROID_STAGE_BYTES) || ((Size & 0xf) != 0)) {
    return EFI_UNSUPPORTED;
  }

  *ImageSize = Size;
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
ExitBootServicesForKernel (
  IN EFI_HANDLE  ImageHandle
  )
{
  EFI_STATUS              Status;
  EFI_MEMORY_DESCRIPTOR   *Map;
  UINTN                   MapCapacity;
  UINTN                   MapSize;
  UINTN                   MapKey;
  UINTN                   DescriptorSize;
  UINT32                  DescriptorVersion;
  UINTN                   Attempt;

  Map         = NULL;
  MapCapacity = 0;
  for (Attempt = 0; Attempt < 32; Attempt++) {
    MapSize = MapCapacity;
    Status  = gBS->GetMemoryMap (
                     &MapSize,
                     Map,
                     &MapKey,
                     &DescriptorSize,
                     &DescriptorVersion
                     );
    if (Status == EFI_BUFFER_TOO_SMALL) {
      if (Map != NULL) {
        FreePool (Map);
      }

      MapCapacity = MapSize + 256 * sizeof (EFI_MEMORY_DESCRIPTOR);
      Map         = AllocatePool (MapCapacity);
      if (Map == NULL) {
        return EFI_OUT_OF_RESOURCES;
      }

      continue;
    }

    if (EFI_ERROR (Status)) {
      if (Map != NULL) {
        FreePool (Map);
      }

      return Status;
    }

    Status = gBS->ExitBootServices (ImageHandle, MapKey);
    if (!EFI_ERROR (Status)) {
      return EFI_SUCCESS;
    }
  }

  if (Map != NULL) {
    FreePool (Map);
  }

  return EFI_ABORTED;
}

EFI_STATUS
EFIAPI
RealmeNeo7AndroidBootEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                 Status;
  EFI_LOADED_IMAGE_PROTOCOL  *Loaded;
  UINTN                      FileSize;
  UINT64                     ImageSize;
  UINT64                     FdtAddress;
  UINT64                     FdtBytes;
  UINT64                     InitrdStart;
  UINT64                     InitrdEnd;

  (VOID)SystemTable;

  Status = FindAndroidFdt (&FdtAddress, &FdtBytes, &InitrdStart, &InitrdEnd);
  if (EFI_ERROR (Status)) {
    Print (L"AndroidBoot: no usable live FDT/initrd: %r\n", Status);
    return Status;
  }

  Status = ReadAndroidKernel (&FileSize);
  if (EFI_ERROR (Status)) {
    Print (L"AndroidBoot: cannot read the embedded Android kernel: %r\n", Status);
    return Status;
  }

  Status = ValidateAndroidImage (FileSize, &ImageSize);
  if (EFI_ERROR (Status)) {
    Print (L"AndroidBoot: bad arm64 Image header in %lu bytes: %r\n", (UINT64)FileSize, Status);
    return Status;
  }

  ZeroMem (
    (VOID *)(UINTN)(ANDROID_STAGE_ADDRESS + FileSize),
    (UINTN)(ImageSize - FileSize)
    );

  if (RangeOverlaps (ANDROID_LOAD_ADDRESS, ImageSize, FdtAddress, FdtBytes) ||
      RangeOverlaps (ANDROID_LOAD_ADDRESS, ImageSize, InitrdStart, InitrdEnd - InitrdStart))
  {
    Print (L"AndroidBoot: kernel target overlaps the live FDT or initrd\n");
    return EFI_ABORTED;
  }

  Status = gBS->HandleProtocol (ImageHandle, &gEfiLoadedImageProtocolGuid, (VOID **)&Loaded);
  if (EFI_ERROR (Status)) {
    Print (L"AndroidBoot: no loaded-image protocol: %r\n", Status);
    return Status;
  }

  if (RangeOverlaps (
        ANDROID_LOAD_ADDRESS,
        ImageSize,
        (UINT64)(UINTN)Loaded->ImageBase,
        (UINT64)Loaded->ImageSize
        ))
  {
    Print (L"AndroidBoot: kernel target overlaps this application\n");
    return EFI_ABORTED;
  }

  Print (
    L"AndroidBoot: file %lu B, Image %lu B, FDT 0x%lx (%lu B), initrd 0x%lx-0x%lx\n",
    (UINT64)FileSize,
    ImageSize,
    FdtAddress,
    FdtBytes,
    InitrdStart,
    InitrdEnd
    );

  //
  // The kernel no longer depends on the embedded payload after this copy.
  // Do it while boot services and the UEFI page tables are still live, and
  // leave only the P1 marker and the SMC handoff after ExitBootServices.
  //
  CopyMem (
    (VOID *)(UINTN)ANDROID_LOAD_ADDRESS,
    (CONST VOID *)(UINTN)ANDROID_STAGE_ADDRESS,
    (UINTN)ImageSize
    );
  WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)ANDROID_LOAD_ADDRESS, (UINTN)ImageSize);
  InvalidateInstructionCache ();

  Print (
    L"AndroidBoot: image copied to 0x%lx, entering stock kernel at 0x%lx with SMC 0x%lx\n",
    ANDROID_LOAD_ADDRESS,
    ANDROID_LOAD_ADDRESS,
    ANDROID_SMC_ID
    );

  Status = ExitBootServicesForKernel (ImageHandle);
  if (EFI_ERROR (Status)) {
    Print (L"AndroidBoot: ExitBootServices failed: %r\n", Status);
    return Status;
  }

  //
  // Mark the Android segment as the last pmsg write before the SMC. Boot
  // services are gone and nothing below may print. The pmsg reservation is
  // UNCACHEABLE in MemoryMapLib, so the ring bytes are already visible to
  // DRAM; PmsgAppend ends with a barrier, and this extra fence keeps the
  // ordering explicit without issuing by-VA cache maintenance on uncached
  // memory after ExitBootServices.
  //
  PstorePmsgAndroidBegin ();
  MemoryFence ();
  AndroidHandoff (FdtAddress, ANDROID_LOAD_ADDRESS);

  return EFI_SUCCESS;
}
