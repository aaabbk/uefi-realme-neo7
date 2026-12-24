# uefi-realme-neo7

Firmware repo for running UniXNU on the realme Neo7 (RMX5060 / RE6022L1, MediaTek MT6989).
Forked from [`ChallengeThePeak/Silicium-Rothko`](https://github.com/ChallengeThePeak/Silicium-Rothko)
at commit `1042eec40697720087cd0955090766112b243cd0` (the local `upstream` remote).

Added for this board:

- `Platforms/Realme/RealmeNeo7Pkg/` — platform package derived from the MT6989 `rothkoPkg`
  (display, watchdog, memory map, keypad/GPIO, DSC/FDF, DeviceBuild).
- `Resources/Configs/realme-neo7.toml` — FD base/size and boot image parameters.

**State (2026-12-24):** CI run `51499471332` rebuilt the 2 MiB CLANGPDB FD from
`uefi-realme-neo7@4830e304cd`; nothing has been flashed or booted. UFS support is
intentionally absent from this platform for the first bring-up. The rebuilt layout
sets `FD_BASE=0x42000000`, reserves the embedded-payload image as BootShim Source
`0x40000000+0x1EE5000` and moves the UEFI Stack / DXE Heap to
`0x42200000`/`0x42280000`. The FD sha256 is `1a02716e...`; the matching boot image
has `text_offset=0x42000000` and `image_size=0x1EE4150`. Host-verified only: the
previous run `51465075264` still used `FD_BASE=0x40400000` and must not be used
for a device boot.

See `Platforms/Realme/RealmeNeo7Pkg/README.md` for the board inputs, the derived-from-rothko
notes and the list of gates that must be closed before a first `fastboot boot`.

Build entry (on macOS with the EDK2 toolchain):

```sh
python3 Platforms/Realme/RealmeNeo7Pkg/DeviceBuild.py \
  TARGET=DEBUG \
  ENABLE_SECUREBOOT=0 \
  FD_BASE=0x42000000 \
  FD_SIZE=0x200000 \
  FD_BLOCKS=0x200 \
  DEVICE_MODEL=0 \
  DISABLE_DEBUG_MACRO_CHECK=TRUE
```

`FD_BASE` must stay clear of the loaded shim+FD+payload image (see the platform
README). Re-run `/root/XNU/work/unixnu-migration/build-memory-map.py` whenever the
payload size, `FD_BASE`, stack or heap changes.

The matching device repository is `/root/XNU/UniXNU-realme-neo7`.
