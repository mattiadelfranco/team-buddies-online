#!/bin/sh
# fetch_llvm_mac.sh - the clang and lld to ship in the macOS package (tools/package_maker.sh), made for macOS 11 and later:
# Homebrew's only run on the macOS they were made on, and LLVM's own releases have none for Apple silicon. They are conda-forge's
# builds, fixed by their SHA-256; the same LLVM version as the other systems' packages.
#   tools/fetch_llvm_mac.sh <folder>     then LLVM=<folder> TOOL_LIBS="$(echo <folder>/lib/*.dylib)" tools/package_mac.sh ...
set -eu
DEST=${1:?usage: fetch_llvm_mac.sh <folder>}
mkdir -p "$DEST/bin" "$DEST/lib"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
while read -r name sum; do
    curl -fsSL -o "$TMP/$name.conda" "https://conda.anaconda.org/conda-forge/osx-arm64/$name.conda"
    echo "$sum  $TMP/$name.conda" | shasum -a 256 -c - > /dev/null || { echo "$name.conda is not the expected file"; exit 1; }
    mkdir "$TMP/$name"
    unzip -p "$TMP/$name.conda" "pkg-*" | tar -xf - -C "$TMP/$name"
done <<LIST
clang-23-23.1.7-default_h920a4c1_0 6def3dc4606a4e545c8e71d1086b49185ceee08dd4f93daa8d8912e04baf4f9b
lld-23.1.7-hbf1f625_0 e1aac58ddd7a78ed0a9871fdcb87791e7156fe4a63c80028fe4425986431d305
libllvm23-23.1.7-hf2e99a3_0 536cfc9c3a2150feefdf673d8218461ef33cd319d044f3e10cfecd2198617f7b
libclang-cpp23.1-23.1.7-default_h4132f09_0 ca58da80f64e40fb19161fdc4842366f147a0e355ac6a227f6bd60df77a07a59
libcxx-23.1.7-hc645fd0_0 16f8f5fff8f2c67b46309dff79388bcb0967790dca51204cf4e862bad80e0964
zstd-1.6.0-hc9dc16f_0 b16003e36dbfc224fc06e0e789e70a8d17e97872d5b0f2dae9092d3a5394a875
libzlib-1.3.2-hd9a3630_4 0e4f1c06ab6a229b88e87ae0bb0359303cd6ee0d61e26bdeb93fd63e4c321d6e
libxml2-16-2.15.4-h01de95e_2 e218a354fe2f9887d595aa76b0c8a2ce9659a249fbc0d176f7291731526b8e18
libiconv-1.18-he4c29f2_3 689a14968267f2f97c07112fca5636e7d756036b9aee969911267c20bd3eea1f
LIST
cp -L "$TMP"/clang-23-*/bin/clang-23 "$DEST/bin/clang"
cp -L "$TMP"/lld-*/bin/ld64.lld "$DEST/bin/ld64.lld"
for l in libLLVM.23.1 libclang-cpp.23.1 libc++.1 libzstd.1 libz.1 libxml2.16 libiconv.2; do
    cp -L "$TMP"/*/lib/$l.dylib "$DEST/lib/$l.dylib"
done
echo "$DEST"
