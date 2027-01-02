#!/bin/sh
# Run only in isolated host cross-build environment with a separately built
# pinned Free60 SDK. No deployment, no network, no game input.
set -eu
if [ "$#" -ne 3 ]; then
    echo "usage: build_native_candidate.sh SOURCE_ROOT SDK_PREFIX OUTPUT_DIR" >&2
    exit 2
fi
src=$1 sdk=$2 out=$3
compiler_prefix=/usr/local/xenon
export LC_ALL=C
export PATH="$compiler_prefix/bin:$compiler_prefix/usr/bin:/usr/bin:/bin"
mkdir -p "$out"
test -f "$sdk/app.lds"
test -f "$sdk/usr/lib/libxenon.a"
for n in crt1.o crti.o crtn.o; do
    test -f "$sdk/xenon/lib/$n"
done
xenon-g++ --version
xenon-g++ -dumpmachine
flags="-DXENON -mcpu=cell -mtune=cell -m32 -mpowerpc64 -maltivec -mhard-float -fno-pic -fno-pie"
common="-O2 -std=c++17 -Wall -Wextra -Wpedantic -fno-exceptions -fno-rtti -fno-stack-protector -ffunction-sections -fdata-sections"
# Make startup provenance explicit; the compiler must find the installed
# libxenon CRT, not an unrelated default startup object.
for n in crt1.o crti.o crtn.o; do
    actual=$(xenon-g++ $flags -B"$sdk/xenon/lib/" -print-file-name="$n")
    test "$actual" = "$sdk/xenon/lib/$n"
    sha256sum "$actual"
done
sha256sum "$sdk/app.lds" "$sdk/usr/lib/libxenon.a"
cd "$out"
for name in arch_probe arch_entry bot_policy bot_scheduler synthetic_workload snapshot frame_pipeline diagnostic workload_probe route_field route_follow match_adapter goal_pool motion_bridge motion_probe standalone_probe; do
    xenon-g++ $flags $common -ffreestanding -fstack-usage -I"$src/include" \
        -c "$src/src/$name.cpp" -o "$name.o"
done
# main uses the documented C/C++ runtime startup and official public headers.
xenon-g++ $flags $common -fstack-usage -I"$src/include" -I"$sdk/usr/include" \
    -c "$src/src/native_probe_main.cpp" -o native_probe_main.o
xenon-g++ $flags -static -no-pie -B"$sdk/xenon/lib/" \
    -L"$sdk/usr/lib" -L"$compiler_prefix/xenon/lib/32" \
    -Wl,--gc-sections -Wl,--no-undefined -Wl,-Map,native-probe.map \
    -n -T "$sdk/app.lds" ./*.o -Wl,--start-group -lxenon -lm -lc -lgcc -Wl,--end-group \
    -o native-probe.elf
# Every LOAD input, including zero-contribution archives and compiler CRT,
# must be identified from the actual link map rather than compiler guesses.
# Paths are restricted to original local objects and isolated SDK/compiler.
awk '/^LOAD / { print $2 }' native-probe.map | sort -u > link-inputs.list
while IFS= read -r path; do
    actual=$(readlink -f "$path")
    case "$path:$actual" in
        ./*.o:"$out"/*.o|/output/sdk/*:/output/sdk/*|/usr/local/xenon/*:/usr/local/xenon/*) ;;
        *) echo "unexpected link input" >&2; exit 1 ;;
    esac
    test -f "$actual"
    sha256sum "$path"
done < link-inputs.list > link-inputs.txt
# Upstream devkitxenon/rules describes this launch-image conversion.
xenon-objcopy -O elf32-powerpc --adjust-vma 0x80000000 native-probe.elf native-probe.elf32
xenon-strip native-probe.elf32
sha256sum native-probe.elf native-probe.elf32 native-probe.map
