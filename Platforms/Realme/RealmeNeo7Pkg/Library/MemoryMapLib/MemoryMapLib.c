#include <Library/MemoryMapLib.h>

//
// realme Neo7 (RMX5060 / RE6022L1, MT6989) memory map for the first UEFI bring-up.
//
// Generated from /root/XNU/dts/live.dts /reserved-memory (48 live reservations
// below 4 GiB) by /root/XNU/work/unixnu-migration/build-memory-map.py.
// The device only maps RAM below 4 GiB here: the PEI translation tables of this
// firmware generation cover that range (same limitation as the rothko reference).
//
// The Android chainload kernel adds roughly 15 MiB to the compressed payload,
// so the old 0x42000000 FD boundary would be overwritten by the payload. The
// whole boot image window is reserved at 0x40000000..0x44000000 and the 2 MiB
// FD is relocated to 0x44000000. The stack and heap follow it; a fixed staging
// window at 0x45280000 holds the stock Android Image until the UEFI application
// copies it to 0x40000000 and hands control to ATF.
//
// Explicit handoff ranges:
//   BootShim Source  0x40000000 + 0x4000000  (Reserved: shim+FD source+payload,
//                                            up to the 64 MiB boot_img limit)
//   UEFI FD          0x44000000 + 0x200000  (Resources/Configs/realme-neo7.toml)
//   UEFI Stack       0x44200000 + 0x40000  (DSC PcdCPUCoresStackBase)
//   DXE Heap         0x44280000 + 0x1000000
//   Android Staging  0x45280000 + 0x2400000 (RealmeNeo7AndroidBoot)
//   LK DTB           0x47C80000 + 0x400000  (stock vendor_boot tag_addr)
//   Payload Mailbox  0xA70FF000 + 0x001000  (UniXNURamDiskDxe reads UNXNRDK1 here)
//   Display Reserved 0xFD72F000 + 0x28D0000 (mblock-15-framebuffer / atag,videolfb)
//   Android Initrd   0x66F00000 + 0x90FE000  (ABL-assembled vendor+init_boot
//                                            ramdisk, live /chosen initrd)
//
// The UniXNU payload travels compressed inside boot.img
// (embed_ramdisk_in_kernel); no vendor_boot ramdisk is embedded there. Android
// uses the live ABL-assembled initrd instead, reserved at 0x66F00000.
// shim+FD+payload must fit 0x40000000..0x44000000.
//
// The reserved offsets are from the live device tree. Nothing here is device-tested
// for this firmware: the first boot must be a fastboot boot with a reviewed image.
//
#define SYS_MEM_TESTED (PRESENT | INITIALIZED | TESTED)

STATIC EFI_MEMORY_REGION_DESCRIPTOR gMemoryDescriptor[] = {
  {"GIC Distributor", 0x0C400000, 0x00040000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"GIC Redistributors", 0x0C440000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Pinctrl", 0x10005000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"MIPI TX0", 0x11E90000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Display MMSYS", 0x14000000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"MUTEX DISPSYS0", 0x14001000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Display DISPSYS1", 0x14200000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"MUTEX DISPSYS1", 0x14201000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"DSC0", 0x14206000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"DSI0", 0x1420A000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Display OVLSYS0", 0x14400000, 0x00010000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Display OVLSYS1", 0x14600000, 0x00010000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"Watchdog", 0x1C00B000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"PMIF", 0x1CC04000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},
  {"BootShim Source", 0x40000000, 0x04000000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"UEFI FD", 0x44000000, 0x00200000, AddMem, SYS_MEM, SYS_MEM_TESTED, BsData, WRITE_BACK},
  {"UEFI Stack", 0x44200000, 0x00040000, AddMem, SYS_MEM, SYS_MEM_TESTED, BsData, WRITE_BACK_XN},
  {"Free 02", 0x44240000, 0x00040000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"DXE Heap", 0x44280000, 0x01000000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Android Staging", 0x45280000, 0x02400000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 03", 0x47680000, 0x00600000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"LK DTB", 0x47C80000, 0x00400000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved aee_debug_kinfo", 0x48080000, 0x00010000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Pstore", 0x48090000, 0x000E0000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"Reserved minirdump", 0x48170000, 0x00010000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 04", 0x48180000, 0x00281000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved crypto_hw", 0x48401000, 0x00001000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 05", 0x48402000, 0x003FE000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved BL31-reserved", 0x48800000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 06", 0x48A00000, 0x07600000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved wifi-reserved-memory", 0x50000000, 0x01B00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 07", 0x51B00000, 0x15400000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Android Initrd", 0x66F00000, 0x090FE000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved security_dice_common", 0x6FFFE000, 0x00001000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 08", 0x6FFFF000, 0x00001000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved tee-reserved", 0x70000000, 0x05F00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 09", 0x75F00000, 0x06100000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved adsp_image_reserved", 0x7C000000, 0x01830000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 10", 0x7D830000, 0x007D0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved aee_lk", 0x7E000000, 0x00800000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 11", 0x7E800000, 0x00E00000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved me_gpu_reserved", 0x7F600000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved tee-secmem", 0x7F800000, 0x00500000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved MCUPM-reserved", 0x7FD00000, 0x00100000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 12", 0x7FE00000, 0x00070000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved me_GPUEB_SHARED", 0x7FE70000, 0x00180000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 13", 0x7FFF0000, 0x00008000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved me_CSFFWLOG_reserved", 0x7FFF8000, 0x00004000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved platform_mtksmmu_bl31m", 0x7FFFC000, 0x00003000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved emi_mbist_buf", 0x7FFFF000, 0x00001000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved mm_ccu_reserved", 0x80000000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 14", 0x80200000, 0x0BE00000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved ap_md_nc_smem", 0x8C000000, 0x00130000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 15", 0x8C130000, 0x008D0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved apu_sapu_apurvgzctrlsh", 0x8CA00000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 16", 0x8CC00000, 0x00140000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved apu_apusys-rv_aee-core", 0x8CD40000, 0x002C0000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved reserve-memory-scp_sha", 0x8D000000, 0x01579000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 17", 0x8E579000, 0x00087000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved apu_apusys-rv_secure", 0x8E600000, 0x00600000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved apu_sdsp_mvpugzshmdata", 0x8EC00000, 0x00400000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved scp_aov_reserved", 0x8F000000, 0x00E00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved apu_sdsp_mvpugzshmalgo", 0x8FE00000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 18", 0x90000000, 0x06000000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved shared-dma-pool_wifi-p", 0x96000000, 0x05400000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 19", 0x9B400000, 0x00AF0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved sspm_ap-shared", 0x9BEF0000, 0x00110000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved consys_wifi_emi", 0x9C000000, 0x00C00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved consys_emi", 0x9CC00000, 0x009A0000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved shared-dma-pool_wifi-r", 0x9D5A0000, 0x01B00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 20", 0x9F0A0000, 0x000DF000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved debug_met_res-ram", 0x9F17F000, 0x00C00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved SSPM-reserved", 0x9FD7F000, 0x00280000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 21", 0x9FFFF000, 0x07100000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Payload Mailbox", 0xA70FF000, 0x00001000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 22", 0xA7100000, 0x16B00000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved me_vcp_reserved", 0xBDC00000, 0x00800000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 23", 0xBE400000, 0x000F0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved ccci_tag_mem", 0xBE4F0000, 0x00010000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved SCP-reserved", 0xBE500000, 0x01900000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved atf-log-reserved", 0xBFE00000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 24", 0xC0000000, 0x0A000000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved ap_md_c_smem", 0xCA000000, 0x04360000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 25", 0xCE360000, 0x01CA0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved md_mem_usage", 0xD0000000, 0x02900000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 26", 0xD2900000, 0x00700000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved md_mem_usage", 0xD3000000, 0x00260000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 27", 0xD3260000, 0x00DA0000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved md_mem_usage", 0xD4000000, 0x09470000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 28", 0xDD470000, 0x10190000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved md_mem_usage", 0xED600000, 0x00A00000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 29", 0xEE000000, 0x08000000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved adsp_shared_reserved", 0xF6000000, 0x00C80000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 30", 0xF6C80000, 0x01380000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved platform-debug_dfdmcu_", 0xF8000000, 0x00280000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 31", 0xF8280000, 0x00980000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved platform-debug_dfdsoc_", 0xF8C00000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 32", 0xF8E00000, 0x00200000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved platform_mtksmmu_mpool", 0xF9000000, 0x04400000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Reserved me_GPUmputab_PMA", 0xFD400000, 0x00200000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Free 33", 0xFD600000, 0x000EF000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
  {"Reserved platform-debug_slbc_sh", 0xFD6EF000, 0x00040000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_BACK_XN},
  {"Display Reserved", 0xFD72F000, 0x028D0000, AddMem, MEM_RES, SYS_MEM_TESTED, Reserv, WRITE_THROUGH},
  {"Free 34", 0xFFFFF000, 0x00001000, AddMem, SYS_MEM, SYS_MEM_TESTED, Conv, WRITE_BACK_XN},
};

VOID
GetMemoryMap (
  OUT EFI_MEMORY_REGION_DESCRIPTOR **MemoryDescriptor,
  OUT UINT8                         *MemoryDescriptorCount
  )
{
  *MemoryDescriptor = gMemoryDescriptor;
  *MemoryDescriptorCount = (UINT8)ARRAY_SIZE (gMemoryDescriptor);
}
