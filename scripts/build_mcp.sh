#!/bin/bash
# Builds sqmcp (tools/sqmcp: the direct line between the Claude desktop app and Squelchmoth) for every platform into
# dist/.helpers/. Plain C++11 and sockets, no libraries.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"; OUT=dist/.helpers; mkdir -p "$OUT"
VER=$(grep -m1 'project (${TARGET_NAME} VERSION' CMakeLists.txt | sed 's/.*VERSION \([0-9.]*\).*/\1/')
SRC="tools/sqmcp/main.cpp"; DEF="-DSQMCP_VERSION=\"$VER\""
g++ -O2 -std=c++11 -pthread "$DEF" $SRC -o "$OUT/sqmcp-linux"
X=/home/claude/xwin
clang-cl-18 --target=x86_64-pc-windows-msvc -fuse-ld=lld-link /imsvc$X/crt/include /imsvc$X/sdk/include/ucrt /imsvc$X/sdk/include/um /imsvc$X/sdk/include/shared /EHsc /O2 /MT -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH -D_CRT_SECURE_NO_WARNINGS -Wno-unused-command-line-argument \
    "/DSQMCP_VERSION=\"$VER\"" $SRC /Fo"$OUT/" /Fe"$OUT/sqmcp.exe" /link /libpath:$X/crt/lib/x86_64 /libpath:$X/sdk/lib/um/x86_64 /libpath:$X/sdk/lib/ucrt/x86_64 /machine:x64 /subsystem:console ws2_32.lib shell32.lib >/dev/null
rm -f "$OUT"/*.obj
Z=/home/claude/zigmac/bin; SDK=/home/claude/macsdk/MacOSX14.5.sdk     # -Wl,-S: no build-machine paths in the program
$Z/x86_64-apple-darwin-clang++ -O2 -std=c++11 -mmacosx-version-min=11.0 -g0 -isysroot $SDK -Wl,-headerpad_max_install_names -Wl,-S "$DEF" $SRC -o "$OUT/sqmcp-mac-x86_64"
$Z/arm64-apple-darwin-clang++  -O2 -std=c++11 -mmacosx-version-min=11.0 -g0 -isysroot $SDK -Wl,-headerpad_max_install_names -Wl,-S "$DEF" $SRC -o "$OUT/sqmcp-mac-arm64"
/usr/lib/llvm-18/bin/llvm-lipo -create "$OUT/sqmcp-mac-x86_64" "$OUT/sqmcp-mac-arm64" -output "$OUT/sqmcp-mac-universal"
ls -la "$OUT"/sqmcp*
