# uefi-realme-neo7

Firmware repo for running UniXNU on the realme Neo7 (RMX5060 / RE6022L1, MediaTek MT6989).
Forked from [`ChallengeThePeak/Silicium-Rothko`](https://github.com/ChallengeThePeak/Silicium-Rothko)
at commit `1042eec40697720087cd0955090766112b243cd0` (the local `upstream` remote).

Added for this board:

- `Platforms/Realme/RealmeNeo7Pkg/` — platform package derived from the MT6989 `rothkoPkg`
  (display, watchdog, memory map, keypad/GPIO, DSC/FDF, DeviceBuild).
- `Resources/Configs/realme-neo7.toml` — FD base/size and boot image parameters.

**State (2026-12-23):** source-only. No EDK2 build on this host (no clang/lld/iasl);
nothing has been flashed or booted. UFS support is intentionally absent from this
platform for the first bring-up.

See `Platforms/Realme/RealmeNeo7Pkg/README.md` for the board inputs, the derived-from-rothko
notes and the list of gates that must be closed before a first `fastboot boot`.

Build entry (on macOS with the EDK2 toolchain):

```sh
python3 Platforms/Realme/RealmeNeo7Pkg/DeviceBuild.py \
  TARGET=DEBUG \
  ENABLE_SECUREBOOT=0 \
  FD_BASE=0x40400000 \
  FD_SIZE=0x200000 \
  FD_BLOCKS=0x200 \
  DEVICE_MODEL=0 \
  DISABLE_DEBUG_MACRO_CHECK=TRUE
```

The matching device repository is `/root/XNU/UniXNU-realme-neo7`.
