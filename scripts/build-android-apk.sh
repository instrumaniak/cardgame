#!/usr/bin/env bash
# Build a verified debug-signed APK for one Android ABI (arm64-v8a default).
# Usage: ./scripts/build-android-apk.sh [arm64-v8a|armeabi-v7a]
# Output: dist/cardgame-<ABI>-debug.apk (override with OUTPUT_APK).
#
# Environment (all optional except toolchain discovery):
#   ANDROID_SDK_ROOT / ANDROID_HOME, ANDROID_NDK, JAVA_HOME, CMAKE, NINJA
#   MIN_SDK=21 TARGET_SDK=36 COMPILE_SDK=36 ANDROID_BUILD_TOOLS=<ver|path>
#   ANDROID_STL=c++_static VERSION_CODE=1 VERSION_NAME=1.0
#   KEYSTORE, KEY_ALIAS, ANDROID_KEYSTORE_PASSWORD, ANDROID_KEY_PASSWORD
#   OUTPUT_APK, KEEP_WORK=1
set -euo pipefail
umask 077

ABI="${1:-arm64-v8a}"
if [[ $# -gt 1 ]]; then
  echo "error: expected at most one ABI argument" >&2
  exit 2
fi
case "$ABI" in
  arm64-v8a | armeabi-v7a) ;;
  *)
    echo "error: unsupported ABI '$ABI' (expected arm64-v8a or armeabi-v7a)" >&2
    exit 2
    ;;
esac

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"

MIN_SDK="${MIN_SDK:-21}"
TARGET_SDK="${TARGET_SDK:-36}"
COMPILE_SDK="${COMPILE_SDK:-36}"
VERSION_CODE="${VERSION_CODE:-1}"
VERSION_NAME="${VERSION_NAME:-1.0}"
ANDROID_STL="${ANDROID_STL:-c++_static}"
KEY_ALIAS="${KEY_ALIAS:-androiddebugkey}"

die() {
  echo "error: $*" >&2
  exit 1
}

require_dir() {
  [[ -d "$1" ]] || die "$2 not found: $1"
}

require_file() {
  [[ -f "$1" ]] || die "$2 not found: $1"
}

require_executable() {
  [[ -x "$1" ]] || die "$2 not executable: $1"
}

highest_dir() {
  # $1 = parent dir; prints highest version-named subdirectory.
  local parent="$1"
  local tmp_list
  tmp_list="$(mktemp)"
  # shellcheck disable=SC2064
  trap "rm -f -- '$tmp_list'" RETURN
  [[ -d "$parent" ]] || return 1
  find "$parent" -mindepth 1 -maxdepth 1 -type d > "$tmp_list" || return 1
  sort -V "$tmp_list" | tail -n 1
}

# --- SDK / NDK ---------------------------------------------------------------
SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/Android/Sdk}}"
require_dir "$SDK_ROOT" "Android SDK (set ANDROID_SDK_ROOT or ANDROID_HOME)"

if [[ -n "${ANDROID_NDK:-}" ]]; then
  NDK_ROOT="$ANDROID_NDK"
elif [[ -n "${ANDROID_NDK_ROOT:-}" ]]; then
  NDK_ROOT="$ANDROID_NDK_ROOT"
elif [[ -n "${ANDROID_NDK_HOME:-}" ]]; then
  NDK_ROOT="$ANDROID_NDK_HOME"
else
  NDK_ROOT="$(highest_dir "$SDK_ROOT/ndk" | tail -n 1 || true)"
fi
[[ -n "$NDK_ROOT" ]] || die "Android NDK not found under $SDK_ROOT/ndk"
if [[ "$(basename -- "$NDK_ROOT")" != "26.1.10909125" ]]; then
  echo "warning: NDK $(basename -- "$NDK_ROOT") selected (verified with 26.1.10909125); pin ANDROID_NDK for reproducibility" >&2
fi
require_file "$NDK_ROOT/build/cmake/android.toolchain.cmake" "NDK toolchain file"

ANDROID_JAR="$SDK_ROOT/platforms/android-$COMPILE_SDK/android.jar"
require_file "$ANDROID_JAR" "platform android.jar (install platforms;android-$COMPILE_SDK)"

# --- Build tools -------------------------------------------------------------
if [[ -n "${ANDROID_BUILD_TOOLS:-}" ]]; then
  if [[ -d "${ANDROID_BUILD_TOOLS}" ]]; then
    BUILD_TOOLS_DIR="$ANDROID_BUILD_TOOLS"
  else
    BUILD_TOOLS_DIR="$SDK_ROOT/build-tools/$ANDROID_BUILD_TOOLS"
  fi
else
  BUILD_TOOLS_DIR="$(highest_dir "$SDK_ROOT/build-tools" | tail -n 1 || true)"
fi
[[ -n "$BUILD_TOOLS_DIR" ]] || die "Android build-tools not found"
if [[ "$(basename -- "$BUILD_TOOLS_DIR")" != "35.0.0" ]]; then
  echo "warning: build-tools $(basename -- "$BUILD_TOOLS_DIR") selected (verified with 35.0.0); pin ANDROID_BUILD_TOOLS for reproducibility" >&2
fi
AAPT="$BUILD_TOOLS_DIR/aapt"
D8="$BUILD_TOOLS_DIR/d8"
ZIPALIGN="$BUILD_TOOLS_DIR/zipalign"
APKSIGNER="$BUILD_TOOLS_DIR/apksigner"
require_executable "$AAPT" "aapt"
require_executable "$D8" "d8"
require_executable "$ZIPALIGN" "zipalign"
require_executable "$APKSIGNER" "apksigner"

# --- JDK ---------------------------------------------------------------------
if [[ -n "${JAVA_HOME:-}" ]]; then
  JAVAC="$JAVA_HOME/bin/javac"
  KEYTOOL="$JAVA_HOME/bin/keytool"
elif [[ -x /usr/lib/jvm/java-17-openjdk-amd64/bin/javac ]]; then
  JAVAC="/usr/lib/jvm/java-17-openjdk-amd64/bin/javac"
  KEYTOOL="/usr/lib/jvm/java-17-openjdk-amd64/bin/keytool"
elif [[ -d "$HOME/jdks" ]]; then
  # Persistent per-user JDK installs (never /tmp; see docs/android.md).
  JDK_CANDIDATE="$(find "$HOME/jdks" -mindepth 1 -maxdepth 1 -type d -name 'jdk-17*' | sort -V | tail -n 1)"
  if [[ -n "$JDK_CANDIDATE" && -x "$JDK_CANDIDATE/bin/javac" ]]; then
    JAVAC="$JDK_CANDIDATE/bin/javac"
    KEYTOOL="$JDK_CANDIDATE/bin/keytool"
  else
    JAVAC="$(command -v javac || true)"
    KEYTOOL="$(command -v keytool || true)"
  fi
else
  JAVAC="$(command -v javac || true)"
  KEYTOOL="$(command -v keytool || true)"
fi
[[ -n "$JAVAC" && -x "$JAVAC" ]] || die "javac not found (set JAVA_HOME to JDK 17+)"
[[ -n "$KEYTOOL" && -x "$KEYTOOL" ]] || die "keytool not found (set JAVA_HOME to JDK 17+)"

# Align `java` with javac/keytool: d8/apksigner wrappers exec `java` from PATH.
JDK_HOME="$(dirname -- "$(dirname -- "$JAVAC")")"
export JAVA_HOME="$JDK_HOME"
export PATH="$JDK_HOME/bin:$PATH"
JAVA_MAJOR="$("$JDK_HOME/bin/javac" -version 2>&1 | grep -oE '[0-9]+' | head -n 1)"
[[ -n "$JAVA_MAJOR" ]] || die "cannot determine javac version"
if [[ "$JAVA_MAJOR" -lt 17 ]]; then
  die "JDK 17+ required (found javac major $JAVA_MAJOR at $JDK_HOME)"
fi

# --- CMake / Ninja -----------------------------------------------------------
if [[ -n "${CMAKE:-}" ]]; then
  CMAKE_BIN="$CMAKE"
elif command -v cmake >/dev/null 2>&1; then
  CMAKE_BIN="$(command -v cmake)"
elif [[ -x "$HOME/.local/bin/cmake" ]]; then
  CMAKE_BIN="$HOME/.local/bin/cmake"
else
  CMAKE_BIN="$(highest_dir "$SDK_ROOT/cmake" | tail -n 1 || true)/bin/cmake"
fi
require_executable "$CMAKE_BIN" "cmake"
CMAKE_VERSION_LINE="$("$CMAKE_BIN" --version | head -n 1)"
CMAKE_VERSION="$(printf '%s' "$CMAKE_VERSION_LINE" | grep -oE '[0-9]+\.[0-9]+(\.[0-9]+)?' | head -n 1)"
if [[ "$CMAKE_VERSION" != 3.30.5 ]]; then
  echo "warning: cmake $CMAKE_VERSION selected (verified with 3.30.5); pin CMAKE for reproducibility" >&2
fi
case "$CMAKE_VERSION" in
  3.25* | 3.26* | 3.27* | 3.28* | 3.29* | 3.30*) ;;
  *)
    if [[ "$(printf '%s\n%s\n' "3.25" "$CMAKE_VERSION" | sort -V | head -n 1)" != "3.25" ]]; then
      die "cmake >= 3.25 required (found: $CMAKE_VERSION_LINE)"
    fi
    ;;
esac

if [[ -n "${NINJA:-}" ]]; then
  NINJA_BIN="$NINJA"
elif command -v ninja >/dev/null 2>&1; then
  NINJA_BIN="$(command -v ninja)"
elif [[ -x "$HOME/.local/bin/ninja" ]]; then
  NINJA_BIN="$HOME/.local/bin/ninja"
else
  NINJA_BIN="$(highest_dir "$SDK_ROOT/cmake" | tail -n 1 || true)/bin/ninja"
fi
require_executable "$NINJA_BIN" "ninja"

# --- Keystore (local debug only; never committed) ----------------------------
# Passwords are scoped inline to keytool/apksigner invocations only (env:
# form) — never exported to the whole script's subprocesses, never printed.
if [[ -n "${KEYSTORE:-}" && "$(basename -- "$KEYSTORE")" != "debug.keystore" ]]; then
  echo "warning: custom KEYSTORE set; staged manifest will still be marked debuggable=true (debug flavor)" >&2
fi
KEYSTORE="${KEYSTORE:-$HOME/.android/debug.keystore}"
KS_PASS_VALUE="${ANDROID_KEYSTORE_PASSWORD:-android}"
KEY_PASS_VALUE="${ANDROID_KEY_PASSWORD:-android}"

if [[ ! -f "$KEYSTORE" ]]; then
  KS_DIR="$(dirname -- "$KEYSTORE")"
  mkdir -p -- "$KS_DIR"
  if [[ "$KS_DIR" != "." && "$KS_DIR" != "/" && "$KS_DIR" != "$REPO_ROOT" ]]; then
    chmod 700 -- "$KS_DIR" || true
  fi
  KEYTOOL_OUT="$(ANDROID_KEYSTORE_PASSWORD="$KS_PASS_VALUE" ANDROID_KEY_PASSWORD="$KEY_PASS_VALUE" \
    "$KEYTOOL" -genkeypair -v \
    -keystore "$KEYSTORE" \
    -storepass:env ANDROID_KEYSTORE_PASSWORD \
    -keypass:env ANDROID_KEY_PASSWORD \
    -alias "$KEY_ALIAS" -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=Android Debug,O=Android,C=US" 2>&1)" \
    || { printf '%s\n' "$KEYTOOL_OUT" >&2; die "failed to create debug keystore at $KEYSTORE"; }
fi
chmod 600 -- "$KEYSTORE" || true
KEYTOOL_LIST_OUT="$(ANDROID_KEYSTORE_PASSWORD="$KS_PASS_VALUE" \
  "$KEYTOOL" -list -keystore "$KEYSTORE" -storepass:env ANDROID_KEYSTORE_PASSWORD \
  -alias "$KEY_ALIAS" 2>&1)" \
  || { printf '%s\n' "$KEYTOOL_LIST_OUT" >&2; die "debug keystore alias '$KEY_ALIAS' not usable in $KEYSTORE"; }

# --- Repository inputs --------------------------------------------------------
for required_dir in assets/img assets/fonts assets/data android; do
  require_dir "$REPO_ROOT/$required_dir" "required directory $required_dir"
done
# Audio is synthesized code (T046), never a shipped file: a stray
# assets/audio/ would otherwise be staged into the APK as dead bytes
# (the expected-entry set below is derived from disk). Refuse it.
if [[ -e "$REPO_ROOT/assets/audio" ]]; then
  die "assets/audio must not exist (audio is synthesized in-process, T046); move stray audio files out of the shipped assets tree"
fi
for required_json in biomes.json cards.json heroes.json items.json levels.json; do
  require_file "$REPO_ROOT/assets/data/$required_json" "required shipped JSON $required_json"
done
require_file "$REPO_ROOT/android/AndroidManifest.xml" "Android manifest"
require_file "$REPO_ROOT/android/NativeLoader.java" "NativeLoader.java"
require_file "$REPO_ROOT/CMakeLists.txt" "CMakeLists.txt"

if [[ -n "$(find "$REPO_ROOT/assets" -name 'save.json' -print -quit)" ]]; then
  die "save.json must not exist under shipped assets/"
fi
if [[ -n "$(find "$REPO_ROOT/assets" \( -name '*.tmp' -o -name '*.bak' -o -name '*.corrupt' -o -name '*.keystore' -o -name '*.jks' -o -name '*.p12' -o -name '*.key' -o -name '*.pem' \) -print -quit)" ]]; then
  die "forbidden generated/secret file under shipped assets/"
fi

# Duplicate basenames (without extension) would collide in ResourceManager keys.
check_duplicate_stems() {
  local dir="$1"
  local dup=""
  find "$dir" -maxdepth 1 -type f -printf '%f\n' \
    | sed -E 's/\.[^/.]+$//' | sort > "$WORK_ROOT/stems.txt"
  uniq -d "$WORK_ROOT/stems.txt" > "$WORK_ROOT/dups.txt"
  dup="$(head -n 1 "$WORK_ROOT/dups.txt")"
  [[ -z "$dup" ]] || die "duplicate asset basename stem '$dup' in $dir"
}

# --- Workspace ----------------------------------------------------------------
# Per-ABI CMake build dir also hosts packaging intermediates (android-stage/)
# and the final APK goes to dist/ — repo root stays free of build artifacts.
BUILD_DIR="$REPO_ROOT/build-android-$ABI"
WORK_ROOT="$BUILD_DIR/android-stage"
STAGE_DIR="$WORK_ROOT/stage"
OUTPUT_APK="${OUTPUT_APK:-$REPO_ROOT/dist/cardgame-$ABI-debug.apk}"
case "$OUTPUT_APK" in
  /*) ;;
  *) OUTPUT_APK="$REPO_ROOT/$OUTPUT_APK" ;;
esac

cleanup_work() {
  if [[ "${KEEP_WORK:-0}" == "1" ]]; then
    return 0
  fi
  case "$WORK_ROOT" in
    "$REPO_ROOT"/build-android-*/android-stage)
      rm -rf -- "$WORK_ROOT"
      ;;
    *)
      echo "warning: refusing to clean unexpected work dir" >&2
      ;;
  esac
}
trap cleanup_work EXIT

# Wipe staged outputs from any previous (possibly KEEP_WORK/interrupted) run
# so deleted assets/classes can never leak into a fresh APK. Guarded prefix.
case "$WORK_ROOT" in
  "$REPO_ROOT"/build-android-*/android-stage) ;;
  *)
    die "refusing to wipe unexpected work dir: $WORK_ROOT"
    ;;
esac
rm -rf -- "$STAGE_DIR" "$WORK_ROOT/classes" "$WORK_ROOT/dex" "$WORK_ROOT/generated"
mkdir -p -- \
  "$WORK_ROOT/generated" \
  "$WORK_ROOT/classes" \
  "$WORK_ROOT/dex" \
  "$STAGE_DIR/asset-stage" \
  "$STAGE_DIR/lib/$ABI" \
  "$STAGE_DIR/res" \
  "$STAGE_DIR/src/com/dropvolunteer/cardgame"

# Resource manifest must match shipped files exactly (no unlisted asset).
# Audio is synthesized code (T046), not a shipped file kind: there is no
# assets/audio/ directory to list, find, or de-duplicate (GNU find on a
# missing directory exits non-zero, which pipefail would turn fatal).
grep -oE '"assets/(img|fonts)/[^"]+"' "$REPO_ROOT/src/core/resource.cpp" \
  | tr -d '"' | sort -u > "$WORK_ROOT/listed-assets.txt"
# Fonts are compared TTF-only against the manifest (T047): the
# OFL-*.txt licence texts in assets/fonts/ are not in the Android
# manifest, but still stage into the APK via the blanket
# `cp -R assets/.` below. Both finds are flat (-maxdepth 1, %f) so a
# nested .ttf cannot mask a missing top-level font.
{
  find "$REPO_ROOT/assets/img" -type f -printf 'assets/img/%f\n'
  find "$REPO_ROOT/assets/fonts" -maxdepth 1 -type f -name '*.ttf' -printf 'assets/fonts/%f\n'
} | sort > "$WORK_ROOT/ondisk-assets.txt"
if ! diff -u "$WORK_ROOT/listed-assets.txt" "$WORK_ROOT/ondisk-assets.txt" > "$WORK_ROOT/assets-diff.txt"; then
  cat "$WORK_ROOT/assets-diff.txt" >&2
  die "resource.cpp Android manifest does not match shipped assets"
fi
# Exact fonts-dir allowlist (T047): manifest TTFs + the OFL text,
# nothing else and nothing missing. Anything stray here would otherwise
# be staged into the APK by the blanket copy below, and a missing OFL
# text would silently drop a licence from the package. (Mirrors the
# check_assets.py EXPECTED_FONTS policy; keep the two in sync.)
grep '^assets/fonts/' "$WORK_ROOT/listed-assets.txt" | sort -u \
  > "$WORK_ROOT/fonts-expected.txt"
printf '%s\n' \
  "assets/fonts/OFL-Alegreya.txt" >> "$WORK_ROOT/fonts-expected.txt"
sort -u -o "$WORK_ROOT/fonts-expected.txt" "$WORK_ROOT/fonts-expected.txt"
find "$REPO_ROOT/assets/fonts" -mindepth 1 -printf 'assets/fonts/%P\n' | sort \
  > "$WORK_ROOT/fonts-ondisk.txt"
if ! diff -u "$WORK_ROOT/fonts-expected.txt" "$WORK_ROOT/fonts-ondisk.txt" \
  > "$WORK_ROOT/fonts-allowlist-diff.txt"; then
  cat "$WORK_ROOT/fonts-allowlist-diff.txt" >&2
  die "assets/fonts/ must contain exactly the manifest TTFs + OFL licence texts"
fi
for asset_dir in "$REPO_ROOT/assets/img" "$REPO_ROOT/assets/fonts"; do
  check_duplicate_stems "$asset_dir"
done

# --- Native build -------------------------------------------------------------
"$CMAKE_BIN" -S "$REPO_ROOT" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$NDK_ROOT/build/cmake/android.toolchain.cmake" \
  -DCMAKE_SYSTEM_NAME=Android \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_STANDARD=17 \
  -DANDROID_ABI="$ABI" \
  -DANDROID_PLATFORM="android-$MIN_SDK" \
  -DANDROID_STL="$ANDROID_STL" \
  -DPLATFORM=Android \
  -DBUILD_SHARED_LIBS=OFF \
  -DCARDGAME_BUILD_TESTS=OFF \
  -DCARDGAME_DEBUG_TOOLS=OFF \
  -DCARDGAME_TRACY=OFF \
  -DBUILD_EXAMPLES=OFF \
  -DCMAKE_MAKE_PROGRAM="$NINJA_BIN"

"$CMAKE_BIN" --build "$BUILD_DIR" --target main

LIBMAIN="$BUILD_DIR/lib/$ABI/libmain.so"
require_file "$LIBMAIN" "libmain.so for $ABI"

# NOTE: build host is Linux-only in practice (GNU find -printf / sort -V);
# the darwin tags below are reserved and currently unreachable on macOS.
case "$(uname -s)-$(uname -m)" in
  Linux-x86_64) NDK_HOST_TAG="linux-x86_64" ;;
  Linux-aarch64 | Linux-arm64) NDK_HOST_TAG="linux-aarch64" ;;
  Darwin-x86_64) NDK_HOST_TAG="darwin-x86_64" ;;
  Darwin-arm64) NDK_HOST_TAG="darwin-arm64" ;;
  *) die "unsupported build host: $(uname -s)-$(uname -m)" ;;
esac
for host_tool in strings python3 unzip sha256sum; do
  command -v "$host_tool" >/dev/null 2>&1 || die "required host tool not found: $host_tool"
done
LLVM_BIN="$NDK_ROOT/toolchains/llvm/prebuilt/$NDK_HOST_TAG/bin"
require_executable "$LLVM_BIN/llvm-readelf" "llvm-readelf (required)"
require_executable "$LLVM_BIN/llvm-nm" "llvm-nm (required)"
READELF_OUT="$("$LLVM_BIN/llvm-readelf" -h "$LIBMAIN")"
printf '%s' "$READELF_OUT" | grep -q 'Type:.*DYN' || die "libmain.so is not ET_DYN"
if [[ "$ABI" == "arm64-v8a" ]]; then
  printf '%s' "$READELF_OUT" | grep -q 'Machine:.*AArch64' || die "libmain.so is not AArch64"
  # 16 KiB page devices: every PT_LOAD segment must be 16 KiB aligned.
  "$LLVM_BIN/llvm-readelf" -lW "$LIBMAIN" > "$WORK_ROOT/libmain-phdr.txt"
  python3 - "$WORK_ROOT/libmain-phdr.txt" <<'PYEOF'
import sys
bad = []
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    parts = line.split()
    if parts and parts[0] == "LOAD":
        align = int(parts[-1], 16)
        if align < 16384:
            bad.append(line.strip())
if bad:
    raise SystemExit("arm64 libmain.so PT_LOAD segments not 16 KiB aligned")
PYEOF
else
  printf '%s' "$READELF_OUT" | grep -q 'Machine:.*ARM' || die "libmain.so is not 32-bit ARM"
fi
# File-based grep: grep -q on a pipe would SIGPIPE the producer (pipefail).
"$LLVM_BIN/llvm-nm" -D "$LIBMAIN" > "$WORK_ROOT/libmain-nm.txt"
grep -q 'ANativeActivity_onCreate' "$WORK_ROOT/libmain-nm.txt" \
  || die "libmain.so missing ANativeActivity_onCreate"
grep -q 'android_main' "$WORK_ROOT/libmain-nm.txt" \
  || die "libmain.so missing android_main"
strings "$LIBMAIN" > "$WORK_ROOT/libmain-strings.txt"
if grep -q 'GAME_TEST_' "$WORK_ROOT/libmain-strings.txt"; then
  die "libmain.so contains desktop GAME_TEST_* hooks"
fi

# --- Stage package -------------------------------------------------------------
cp -R -- "$REPO_ROOT/assets/." "$STAGE_DIR/asset-stage/"
# Ship licence/notice texts inside the APK (distributees must receive them).
# LICENSE is optional (project license undecided -> all-rights-reserved
# placeholder may be replaced or removed); NOTICE/THIRD_PARTY are required.
mkdir -p -- "$STAGE_DIR/asset-stage/licences"
cp -- "$REPO_ROOT/NOTICE" "$REPO_ROOT/THIRD_PARTY_LICENSES" \
  "$STAGE_DIR/asset-stage/licences/"
if [[ -f "$REPO_ROOT/LICENSE" ]]; then
  cp -- "$REPO_ROOT/LICENSE" "$STAGE_DIR/asset-stage/licences/"
fi
if [[ -d "$REPO_ROOT/android/res" ]]; then
  cp -R -- "$REPO_ROOT/android/res/." "$STAGE_DIR/res/"
fi
cp -- "$LIBMAIN" "$STAGE_DIR/lib/$ABI/libmain.so"
cp -- "$REPO_ROOT/android/NativeLoader.java" \
  "$STAGE_DIR/src/com/dropvolunteer/cardgame/NativeLoader.java"

EXTRA_LIBS=()
if [[ "$ANDROID_STL" == "c++_shared" ]]; then
  SHARED_LIB="$NDK_ROOT/toolchains/llvm/prebuilt/$NDK_HOST_TAG/sysroot/usr/lib/$ABI/libc++_shared.so"
  require_file "$SHARED_LIB" "libc++_shared.so for $ANDROID_STL"
  cp -- "$SHARED_LIB" "$STAGE_DIR/lib/$ABI/libc++_shared.so"
  EXTRA_LIBS+=("lib/$ABI/libc++_shared.so")
fi

# Staged manifest: fill version/sdk + mark this local debug artifact debuggable.
# Source manifest stays production-safe (debuggable=false). Exact-match replace.
cp -- "$REPO_ROOT/android/AndroidManifest.xml" "$STAGE_DIR/AndroidManifest.xml"
python3 - "$STAGE_DIR/AndroidManifest.xml" "$VERSION_CODE" "$VERSION_NAME" "$MIN_SDK" "$TARGET_SDK" <<'PYEOF'
import sys
path, version_code, version_name, min_sdk, target_sdk = sys.argv[1:6]
text = open(path, encoding="utf-8").read()
replacements = [
    ('android:versionCode="1"', f'android:versionCode="{version_code}"'),
    ('android:versionName="1.0"', f'android:versionName="{version_name}"'),
    ('android:minSdkVersion="21"', f'android:minSdkVersion="{min_sdk}"'),
    ('android:targetSdkVersion="36"', f'android:targetSdkVersion="{target_sdk}"'),
    ('android:debuggable="false"', 'android:debuggable="true"'),
]
for old, new in replacements:
    if text.count(old) != 1:
        raise SystemExit(f"manifest placeholder not found exactly once: {old}")
    text = text.replace(old, new)
open(path, "w", encoding="utf-8").write(text)
PYEOF

# --- Resources -> unsigned APK -------------------------------------------------
UNSIGNED_APK="$WORK_ROOT/unsigned.apk"
"$AAPT" package -f -m \
  -S "$STAGE_DIR/res" \
  -A "$STAGE_DIR/asset-stage" \
  -J "$WORK_ROOT/generated" \
  -M "$STAGE_DIR/AndroidManifest.xml" \
  -I "$ANDROID_JAR" \
  -F "$UNSIGNED_APK"

R_JAVA="$WORK_ROOT/generated/com/dropvolunteer/cardgame/R.java"
require_file "$R_JAVA" "generated R.java"

# --- Java -> DEX ---------------------------------------------------------------
"$JAVAC" -source 8 -target 8 -classpath "$ANDROID_JAR" -d "$WORK_ROOT/classes" \
  "$R_JAVA" "$STAGE_DIR/src/com/dropvolunteer/cardgame/NativeLoader.java"

mapfile -d '' CLASS_FILES < <(find "$WORK_ROOT/classes" -name '*.class' -print0)
[[ "${#CLASS_FILES[@]}" -gt 0 ]] || die "no compiled classes for d8"
"$D8" --lib "$ANDROID_JAR" --min-api "$MIN_SDK" --release \
  --output "$WORK_ROOT/dex" "${CLASS_FILES[@]}"
require_file "$WORK_ROOT/dex/classes.dex" "classes.dex"
cp -- "$WORK_ROOT/dex/classes.dex" "$STAGE_DIR/classes.dex"

# --- Add contents, align, sign (order is mandatory) ----------------------------
(
  cd -- "$STAGE_DIR"
  "$AAPT" add "$UNSIGNED_APK" classes.dex "lib/$ABI/libmain.so" "${EXTRA_LIBS[@]}"
)

ALIGNED_APK="$WORK_ROOT/aligned.apk"
SIGNED_APK="$WORK_ROOT/signed.apk"
if ! "$ZIPALIGN" -P 16 -f -v 4 "$UNSIGNED_APK" "$ALIGNED_APK" > "$WORK_ROOT/zipalign.log" 2>&1; then
  cat "$WORK_ROOT/zipalign.log" >&2
  die "zipalign failed"
fi
ANDROID_KEYSTORE_PASSWORD="$KS_PASS_VALUE" ANDROID_KEY_PASSWORD="$KEY_PASS_VALUE" \
  "$APKSIGNER" sign \
  --ks "$KEYSTORE" \
  --ks-key-alias "$KEY_ALIAS" \
  --ks-pass env:ANDROID_KEYSTORE_PASSWORD \
  --key-pass env:ANDROID_KEY_PASSWORD \
  --out "$SIGNED_APK" "$ALIGNED_APK" \
  || die "apksigner sign failed"
if ! "$APKSIGNER" verify --verbose --print-certs "$SIGNED_APK" > "$WORK_ROOT/apksigner-verify.log" 2>&1; then
  cat "$WORK_ROOT/apksigner-verify.log" >&2
  die "apksigner verify failed"
fi
if ! "$ZIPALIGN" -c -P 16 -v 4 "$SIGNED_APK" > "$WORK_ROOT/zipalign-check.log" 2>&1; then
  cat "$WORK_ROOT/zipalign-check.log" >&2
  die "zipalign -c verification failed"
fi

# --- Verify final APK ----------------------------------------------------------
unzip -l "$SIGNED_APK" > "$WORK_ROOT/apk-listing.txt"
require_apk_entry() {
  grep -q " $1\$" "$WORK_ROOT/apk-listing.txt" || die "APK missing entry: $1"
}
require_apk_entry "AndroidManifest.xml"
require_apk_entry "classes.dex"
require_apk_entry "lib/$ABI/libmain.so"
require_apk_entry "assets/data/cards.json"
require_apk_entry "assets/data/items.json"
require_apk_entry "assets/data/heroes.json"
require_apk_entry "assets/data/levels.json"
require_apk_entry "assets/data/biomes.json"
if grep -q "libcardgame\.so" "$WORK_ROOT/apk-listing.txt"; then
  die "APK must not contain libcardgame.so"
fi
if grep -qE '(^|/)save\.json(\.tmp)?$' "$WORK_ROOT/apk-listing.txt"; then
  die "APK must not contain save.json"
fi
while IFS= read -r -d '' asset_file; do
  rel="${asset_file#"$REPO_ROOT"/}"
  require_apk_entry "$rel"
done < <(find "$REPO_ROOT/assets" -type f -print0)
if [[ -f "$REPO_ROOT/LICENSE" ]]; then
  require_apk_entry "assets/licences/LICENSE"
fi
require_apk_entry "assets/licences/NOTICE"
require_apk_entry "assets/licences/THIRD_PARTY_LICENSES"

# Exact entry set: nothing unexpected (stale staged files, secrets, sources).
{
  find "$REPO_ROOT/assets" -type f -printf 'assets/%P\n'
  printf '%s\n' \
    "assets/licences/NOTICE" \
    "assets/licences/THIRD_PARTY_LICENSES"
  if [[ -f "$REPO_ROOT/LICENSE" ]]; then
    printf '%s\n' "assets/licences/LICENSE"
  fi
} | sort -u > "$WORK_ROOT/expected-assets.txt"
unzip -Z1 "$SIGNED_APK" > "$WORK_ROOT/apk-entries.txt"
while IFS= read -r entry; do
  case "$entry" in
    AndroidManifest.xml | resources.arsc | classes.dex | "lib/$ABI/libmain.so" | META-INF/MANIFEST.MF)
      ;;
    "lib/$ABI/libc++_shared.so")
      [[ "$ANDROID_STL" == "c++_shared" ]] || die "unexpected libc++_shared.so for STL=$ANDROID_STL"
      ;;
    assets/*)
      grep -Fqx -- "$entry" "$WORK_ROOT/expected-assets.txt" \
        || die "unexpected APK asset entry: $entry"
      ;;
    META-INF/*.SF | META-INF/*.RSA | META-INF/*.DSA)
      ;;
    *)
      die "unexpected APK entry: $entry"
      ;;
  esac
done < "$WORK_ROOT/apk-entries.txt"

"$AAPT" dump badging "$SIGNED_APK" > "$WORK_ROOT/badging.txt"
grep -q "package: name='com.dropvolunteer.cardgame'" "$WORK_ROOT/badging.txt" \
  || die "APK package mismatch"
grep -q "versionCode='$VERSION_CODE'" "$WORK_ROOT/badging.txt" \
  || die "APK versionCode mismatch"
grep -q "versionName='$VERSION_NAME'" "$WORK_ROOT/badging.txt" \
  || die "APK versionName mismatch"
grep -q "sdkVersion:'$MIN_SDK'" "$WORK_ROOT/badging.txt" \
  || die "APK minSdk mismatch"
grep -q "targetSdkVersion:'$TARGET_SDK'" "$WORK_ROOT/badging.txt" \
  || die "APK targetSdk mismatch"
grep -q "native-code: '$ABI'" "$WORK_ROOT/badging.txt" \
  || die "APK native-code mismatch (expected $ABI)"
if grep -q "uses-permission" "$WORK_ROOT/badging.txt"; then
  die "APK must not request any permissions"
fi
"$AAPT" dump xmltree "$SIGNED_APK" AndroidManifest.xml > "$WORK_ROOT/manifest-xmltree.txt"
grep -qE "android:screenOrientation\(0x0101001e\)=\(type 0x10\)0x1$" "$WORK_ROOT/manifest-xmltree.txt" \
  || die "APK screenOrientation must be portrait (0x1)"
grep -qE "android:appCategory\(0x01010545\)=\(type 0x10\)0x0$" "$WORK_ROOT/manifest-xmltree.txt" \
  || die "APK appCategory must be game (0x0)"

mkdir -p -- "$(dirname -- "$OUTPUT_APK")"
cp -- "$SIGNED_APK" "$OUTPUT_APK"
[[ -s "$OUTPUT_APK" ]] || die "output APK is empty"
printf 'Built %s\n' "$OUTPUT_APK"
sha256sum "$OUTPUT_APK"
grep "certificate SHA-256" "$WORK_ROOT/apksigner-verify.log" || true
