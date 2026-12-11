#!/usr/bin/env bash
# Builds the small app of smoke/ against an Android archive, the way an app of a user does: the archive is a dependency by its Maven coordinates
# (io.github.libmonero:monero-native-android), which Gradle takes from a repository that this makes from the AAR and its POM, the native code of the
# app is built against the Prefab package, and the Android Gradle plugin packs the libraries into the APK. The tasks to run are the arguments, and by
# default the two that build the app and its test. On a device or an emulator, run connectedDebugAndroidTest: it loads the library from the app,
# reads its ABI version, which has to be the one of the header, and makes a wallet.
#
# It needs the Android SDK (ANDROID_HOME) with the NDK and CMake that the plugin asks for, and Java 17 or newer.
#
# usage: check-app.sh <aar> [<gradle argument>...]
set -euo pipefail

if [ "$#" -lt 1 ]; then
  echo "usage: $0 <aar> [<gradle argument>...]" >&2
  exit 2
fi
aar=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
shift
pom=${aar%.aar}.pom
[ -s "$aar" ] && [ -s "$pom" ] || { echo "$aar and $pom have to exist" >&2; exit 1; }

here=$(cd "$(dirname "$0")" && pwd)
name=$(basename "$aar" .aar)
version=${name#monero-native-android-}
abi=$(awk '/#define MONERO_C_ABI_VERSION_(MAJOR|MINOR|PATCH)/ {printf "%s%s", sep, $3; sep="."}' "$here/../../src/utils/monero_c_utils.h")

repository=$(mktemp -d)
trap 'rm -rf "$repository"' EXIT
folder=$repository/io/github/libmonero/monero-native-android/$version
mkdir -p "$folder"
cp "$aar" "$folder/monero-native-android-$version.aar"
cp "$pom" "$folder/monero-native-android-$version.pom"

if [ "$#" -eq 0 ]; then
  set -- assembleDebug assembleDebugAndroidTest
fi
"$here/smoke/gradlew" -p "$here/smoke" \
  -PmoneroNativeRepository="file://$repository" \
  -PmoneroNativeVersion="$version" \
  -Pandroid.testInstrumentationRunnerArguments.abi="$abi" \
  "$@"
