#!/bin/sh
# Builds VODKA-CoreUltra.exe on Linux or macOS with LLVM (clang, lld-link, llvm-dlltool, llvm-rc):
# no Windows SDK or C runtime needed. LLVM=/path/to/llvm/bin ./build.sh
set -eu
cd "$(dirname "$0")"
LLVM="${LLVM:-/usr/lib/llvm-18/bin}"
mkdir -p out
# The self-healing edits are tested first, with the host's own compiler: a change that breaks them stops here.
if command -v cc >/dev/null 2>&1; then
    cc -std=c11 -Wall -Wextra -Werror -O2 selfheal_test.c -o out/selfheal_test && ./out/selfheal_test
fi
"$LLVM/llvm-dlltool" -m i386:x86-64 -d kernel32.def -l out/kernel32.lib
"$LLVM/llvm-dlltool" -m i386:x86-64 -d user32.def -l out/user32.lib
"$LLVM/llvm-dlltool" -m i386:x86-64 -d comdlg32.def -l out/comdlg32.lib
"$LLVM/llvm-dlltool" -m i386:x86-64 -d advapi32.def -l out/advapi32.lib
"$LLVM/llvm-dlltool" -m i386:x86-64 -d shell32.def -l out/shell32.lib
"$LLVM/clang" --target=x86_64-pc-windows-msvc -std=c11 -O2 -Wall -Wextra -Werror \
    -ffreestanding -fno-builtin -fno-stack-protector -c vodka_coreultra.c -o out/vodka_coreultra.obj
"$LLVM/llvm-rc" /no-preprocess /FO out/vodka_coreultra.res vodka_coreultra.rc
"$LLVM/lld-link" /nologo /subsystem:windows,6.02 /entry:start /nodefaultlib /dynamicbase /nxcompat /highentropyva \
    /opt:ref /release /out:out/VODKA-CoreUltra.exe \
    out/vodka_coreultra.obj out/vodka_coreultra.res out/kernel32.lib out/user32.lib out/comdlg32.lib out/advapi32.lib out/shell32.lib
echo "built out/VODKA-CoreUltra.exe"
