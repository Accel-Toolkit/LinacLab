#!/bin/bash
# Package the Qt Widgets application and only the platform plugins it uses.
set -euo pipefail
cd "$(dirname "$0")"
output="${1:-$PWD/dist}"
build="${2:-$PWD/build-mac}"
prefix="${3:-$(qtpaths --install-prefix)}"
export PATH="$prefix/bin:$PATH"
mkdir -p "$output"
output="$(cd "$output" && pwd)"
app="$output/LinacLab.app"
if [[ -e "$app" ]]; then
  echo "Choose an empty output folder to avoid replacing $app." >&2
  exit 1
fi
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-$(sw_vers -productVersion | cut -d . -f 1-2)}"
cmake --build "$build" --parallel 6
ctest --test-dir "$build" --output-on-failure -j 3
ditto "$build/LinacLab.app" "$app"
root="$app/Contents"
plugins="$root/PlugIns/platforms"
mkdir -p "$plugins"
for name in qcocoa qoffscreen; do
  cp "$(qtpaths --plugin-dir)/platforms/lib$name.dylib" "$plugins/"
done
printf '[Paths]\nPrefix = .\nPlugins = PlugIns\n' > "$root/Resources/qt.conf"
ditto notices "$root/Resources/Notices"
macdeployqt "$app" -no-plugins -no-strip -no-codesign \
  -executable="$plugins/libqcocoa.dylib" -executable="$plugins/libqoffscreen.dylib"
# Some package-manager builds retain their original install IDs and build rpaths.
cd "$root"
shopt -s nullglob
for file in Frameworks/*.dylib Frameworks/*.framework/Versions/A/Qt* PlugIns/platforms/*.dylib MacOS/LinacLab; do
  [[ -f "$file" ]] || continue
  chmod u+w "$file"
  if [[ "$file" = Frameworks/* ]]; then
    id="$(otool -D "$file" | sed -n '2p')"
    if [[ "$id" = /* ]]; then
      install_name_tool -id "@executable_path/../$file" "$file"
    fi
  fi
  while read -r path; do
    case "$path" in
      /opt/*|/Users/*|/private/*|/usr/local/*|@loader_path/../../../../lib|@loader_path/../lib)
        install_name_tool -delete_rpath "$path" "$file" ;;
    esac
  done < <(otool -l "$file" | awk '/cmd LC_RPATH/{getline;getline;print $2}')
  while read -r dep; do
    case "$dep" in
      /System/*|/usr/lib/*) continue ;;
      @loader_path/*) resolved="$(dirname "$file")/${dep#@loader_path/}" ;;
      @executable_path/*) resolved="MacOS/${dep#@executable_path/}" ;;
      @rpath/*) resolved="Frameworks/${dep#@rpath/}" ;;
      *) echo "Unexpected dependency $dep in $file" >&2; exit 1 ;;
    esac
    if [[ ! -f "$resolved" ]]; then echo "Missing dependency $dep in $file" >&2; exit 1; fi
  done < <(otool -L "$file" | awk '/^\t/{print $1}')
done
for lib in Frameworks/*.dylib Frameworks/*.framework PlugIns/platforms/*.dylib; do
  codesign --force --sign - "$lib" 2>> "$output/sign.log"
done
codesign --force --sign - "$app"
codesign --verify --deep --strict --verbose=2 "$app" 2>> "$output/sign.log"
cd "$output"
env -i HOME="$HOME" PATH=/usr/bin:/bin QT_QPA_PLATFORM=offscreen "$app/Contents/MacOS/LinacLab" --smoke
ditto -c -k --sequesterRsrc --keepParent "$app" "LinacLab-macOS-$(uname -m).zip"
shasum -a 256 "LinacLab-macOS-$(uname -m).zip"
