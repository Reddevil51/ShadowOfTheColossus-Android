#!/usr/bin/env bash
# rp6: builds the APK on Ubuntu (WSL) the same way the project's GitHub workflow does.
# Usage, from the repository folder inside WSL:   bash tools/build_rp6_wsl.sh
# The APK lands in app/build/outputs/apk/debug/. First run: ~20-40 min (downloads ~4 GB).
set -euo pipefail
cd "$(dirname "$0")/.."
SDK="${ANDROID_HOME:-$HOME/android-sdk}"

echo "== host packages"
sudo apt-get update -qq
sudo apt-get install -y -qq openjdk-17-jdk-headless ninja-build python3 gzip glslang-tools unzip curl git

if [ ! -x "$SDK/cmdline-tools/latest/bin/sdkmanager" ]; then
    echo "== Android command-line tools"
    mkdir -p "$SDK/cmdline-tools"
    tools_zip=$(curl -fsSL https://dl.google.com/android/repository/repository2-1.xml \
        | grep -o 'commandlinetools-linux-[0-9]*_latest.zip' | sort -t- -k3 -n | uniq | tail -1)
    curl -fsSL -o /tmp/cmdline-tools.zip "https://dl.google.com/android/repository/$tools_zip"
    rm -rf "$SDK/cmdline-tools/latest" /tmp/cmdline-tools
    unzip -q /tmp/cmdline-tools.zip -d /tmp
    mv /tmp/cmdline-tools "$SDK/cmdline-tools/latest"
fi
export ANDROID_HOME="$SDK" ANDROID_SDK_ROOT="$SDK"
export PATH="$SDK/cmdline-tools/latest/bin:$PATH"

echo "== SDK packages (same versions as .github/workflows/build.yml)"
yes | sdkmanager --licenses > /dev/null || true
sdkmanager "platforms;android-36" "build-tools;36.0.0" "ndk;28.2.13676358" "cmake;3.31.5"

echo "== submodules"
git submodule update --init
git -C externals/FEX submodule update --init --depth 1 \
    External/unordered_dense External/rpmalloc External/xxhash External/fmt \
    External/range-v3 Source/Common/cpp-optparse
git -C externals/libadrenotools submodule update --init
git -C externals/zydis submodule update --init

echo "== FEX patches"
for patch in patches/fex/*.patch; do
    git -C externals/FEX apply "$PWD/$patch" 2>/dev/null \
        || git -C externals/FEX apply --reverse --check "$PWD/$patch" 2>/dev/null \
        || { echo "cannot apply $patch"; exit 1; }
done

echo "== APK"
./gradlew assembleDebug --console=plain
ls -la app/build/outputs/apk/debug/
