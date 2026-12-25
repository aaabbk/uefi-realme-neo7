#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${HERE}/../.." && pwd)"
CC="${CC:-cc}"

TMP="$(mktemp -d "${TMPDIR:-/tmp}/pstore-pmsg-test.XXXXXX")"
trap 'rm -rf "${TMP}"' EXIT

"${CC}" -std=c11 -O2 -Wall -Wextra -Werror -DPSTORE_PMSG_HOST_TEST \
  -I"${HERE}/include" \
  -I"${ROOT}/Silicon/Silicium/SiliciumPkg/Include" \
  "${HERE}/test_pstore_pmsg.c" \
  "${ROOT}/Silicon/Silicium/SiliciumPkg/Library/PstorePmsgLib/PstorePmsgLib.c" \
  -o "${TMP}/test_pstore_pmsg"

"${TMP}/test_pstore_pmsg"
