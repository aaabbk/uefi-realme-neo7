[Defines]
  PLATFORM_NAME                  = RealmeNeo7
  PLATFORM_GUID                  = 3C1E7B52-9A64-4F0D-B8E2-71D5C4A90F36
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/RealmeNeo7Pkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = DEBUG|RELEASE
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = RealmeNeo7Pkg/RealmeNeo7.fdf
  USE_CUSTOM_DISPLAY_DRIVER      = 1
  USE_PHYSICAL_TIMER             = 1

!include SiliciumPkg/SiliciumPkg.dsc.inc

[PcdsFixedAtBuild]
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x40000000
  # Android chainload grows the embedded payload past the old 0x42000000 FD
  # boundary. The source window is 0x40000000..0x44000000, the 2 MiB FD is
  # relocated to 0x44000000 and the stack follows at 0x44200000 (MemoryMapLib.c).
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0x44200000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000
  gArmPlatformTokenSpaceGuid.PcdCoreCount|8
  gArmPlatformTokenSpaceGuid.PcdClusterCount|3
  gArmTokenSpaceGuid.PcdGicDistributorBase|0x0C400000
  gArmTokenSpaceGuid.PcdGicRedistributorsBase|0x0C440000
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"realme"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"realme Neo7"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"RMX5060"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"RE6022L1"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"RE6022L1"
  #
  # [k70u-fix 2026-11-02] BDS asserts at BmDriverHealth.c(553) because the FV has no
  # SetupBrowserDxe, so gEfiFormBrowser2ProtocolGuid is absent. UEFI provides this
  # documented switch: a zero PcdDriverHealthConfigureForm disables the check.
  #
  # [k70u-fix 2026-11-02] Panel geometry validated on dali (MT6991) and on
  # the stock LK handoff for rothko: DSC + DSI command mode, 1264x2780, 32bpp.
  # Stride is the pitch the OVL layer actually uses (1280).
  # Delay 0: the framebuffer console must not slow the log down.
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|1264
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|2780
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferStride|1280
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferDelay|0
  #
  # [k70u 2026-11-02] BootManagerMenuApp calls BdsSetConsoleMode(TRUE) before
  # drawing its menu. With these four PCDs left at 0 it looks for a 0x0 GOP
  # mode, fails, and restarts the whole console stack - the menu then draws into
  # a dead device and the screen never shows it. 1264x2780 at 8x19 glyphs is
  # 158x146 text cells.
  #
  #
  gEfiMdeModulePkgTokenSpaceGuid.PcdDriverHealthConfigureForm|{0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0}

[Packages]
  MediaTekPkg/MediaTekPkg.dec

[PcdsPatchableInModule]
  #
  # BootManagerMenuApp 在画菜单前调用 BdsSetConsoleMode(TRUE)，会按这四个 PCD
  # 去找 GOP 模式；留 0 会走到“重启整个控制台驱动”的分支，菜单画到死设备上。
  # 面板 1264x2780，字形 8x19，文本模式即 158x148（按 2780/19 取整为 146，取 146 行）。
  #
  gEfiMdeModulePkgTokenSpaceGuid.PcdSetupVideoHorizontalResolution|1264
  gEfiMdeModulePkgTokenSpaceGuid.PcdSetupVideoVerticalResolution|2780
  gEfiMdeModulePkgTokenSpaceGuid.PcdSetupConOutColumn|158
  gEfiMdeModulePkgTokenSpaceGuid.PcdSetupConOutRow|146

[LibraryClasses]
  MemoryMapLib|RealmeNeo7Pkg/Library/MemoryMapLib/MemoryMapLib.inf
  GpioImplLib|RealmeNeo7Pkg/Library/GpioImplLib/GpioImplLib.inf
  KeypadDeviceLib|RealmeNeo7Pkg/Library/KeypadDeviceLib/KeypadDeviceLib.inf
  UniXNULib|UniXNUPkg/Library/UniXNULib/UniXNULib.inf
  UefiScsiLib|MdePkg/Library/UefiScsiLib/UefiScsiLib.inf

[BuildOptions]
  CLANGDWARF:*_*_*_CC_FLAGS = -fno-stack-protector

[BuildOptions.common.EDKII.DXE_RUNTIME_DRIVER]
  CLANGDWARF:*_*_*_DLINK_FLAGS = -z common-page-size=0x10000

!include RealmeNeo7Pkg/UniXNUConfig.dsc.inc
[Components]
  #
  # MT6989 display: inherits LK's OVL/DSI chain and drives command-mode frame
  # submission (the dali approach). It is the only GOP producer, so the
  # generic SimpleFbDxe stays excluded via USE_CUSTOM_DISPLAY_DRIVER = 1.
  #
  RealmeNeo7Pkg/Drivers/RealmeNeo7DisplayDxe/RealmeNeo7DisplayDxe.inf
  #
  # realme Neo7 keys: volume-down is GPIO pin 11 (GPIO mode, active low), power and
  # volume-up come from MT6363 TOPSTATUS (0x1e, bits 1 and 3, active low). GpioDxe
  # publishes the MediaTek GPIO protocol, KeypadDeviceDxe wraps it into the keypad
  # protocol and KeypadDxe turns that into SimpleTextIn/SimpleTextInputEx.
  #
  MediaTekPkg/Drivers/GpioDxe/GpioDxe.inf
  RealmeNeo7Pkg/Drivers/RealmeNeo7WatchdogDxe/RealmeNeo7WatchdogDxe.inf
  SiliciumPkg/Drivers/KeypadDeviceDxe/KeypadDeviceDxe.inf
  SiliciumPkg/Drivers/KeypadDxe/KeypadDxe.inf
  RealmeNeo7Pkg/Application/RealmeNeo7AndroidBoot/RealmeNeo7AndroidBoot.inf
  RealmeNeo7Pkg/Application/RealmeNeo7Logs/RealmeNeo7Logs.inf

!include RealmeNeo7Pkg/UniXNUComponents.dsc.inc
