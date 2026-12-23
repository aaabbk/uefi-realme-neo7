#
# Include from the RealmeNeo7 platform DSC.
#
# [k70u 2026-11-04] The payload volume is located at run time, not by a fixed
# offset: LK assembles the initrd envelope from the vendor ramdisk followed by
# the init_boot ramdisk, and the stock vendor ramdisk is ~52 MiB of Android
# payload, so the volume we want never starts at a stable offset.  UniXNU's
# current UniXNUPkg no longer has RamDiskOffset/RamDiskSize PCDs; the DXE scans
# for the FAT32 VBR and takes the length from that volume's own BPB.
