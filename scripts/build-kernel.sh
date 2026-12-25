#!/usr/bin/env bash
set -euo pipefail

: "${HAKIOS_ROOT:?Set HAKIOS_ROOT to the directory containing xnu-gpu1a and hakios-xnu-kernel}"
: "${THEOS:?Set THEOS to the Theos installation used for this port}"

XNU_SRC="${XNU_SRC:-$HAKIOS_ROOT/xnu-gpu1a}"
KERNEL_BUILD_DIR="${KERNEL_BUILD_DIR:-$HAKIOS_ROOT/hakios-xnu-kernel}"
DEPS="${DEPS:-$KERNEL_BUILD_DIR/xnu-deps}"
JOBS="${JOBS:-7}"
BUILD_LOG="${BUILD_LOG:-$HAKIOS_ROOT/gpu1a-build-build.log}"

export XNU_SRC THEOS
export RC_DARWIN_KERNEL_VERSION="${RC_DARWIN_KERNEL_VERSION:-12377.121.6}"
export XNU_COMPAT_INC="${XNU_COMPAT_INC:-$DEPS/compat-12377/include}"
export XNU_IIG_SDK="${XNU_IIG_SDK:-MacOSX26.1.sdk}"
export XNU_IIG_OVERRIDE="${XNU_IIG_OVERRIDE:-$DEPS/compat-12377/iig}"
export PATH="$DEPS/host/bin:$PATH"

cd "$KERNEL_BUILD_DIR"
set +e
./xnu-build.sh -j"$JOBS" build > "$BUILD_LOG" 2>&1
rc=$?
set -e
echo "BUILD_RC=$rc"
tail -20 "$BUILD_LOG"
exit "$rc"
