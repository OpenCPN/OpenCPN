#!/usr/bin/env bash
#
# Finishes the iOS app bundle after the link step, as Xcode would:
# the app icon (from the macOS icon) and the compiled launch screen.
#
# Usage: finish-bundle.sh <icns> <launch storyboard> <work dir> <app bundle>
#                         <iphoneos|iphonesimulator> <deployment target>
#
set -euo pipefail

icns="$1"
storyboard="$2"
work="$3"
app="$4"
platform="$5"
target="$6"

# App icon: 1024 px without the frame of the macOS icon (iOS rounds the
# corners itself) and without alpha channel.
catalog="$work/Assets.xcassets"
iconset="$catalog/AppIcon.appiconset"
mkdir -p "$iconset"
sips -s format png "$icns" --out "$work/icon-src.png" > /dev/null
sips --cropToHeightWidth 1000 1000 "$work/icon-src.png" \
  --out "$work/icon-crop.png" > /dev/null
sips -z 1024 1024 "$work/icon-crop.png" --out "$work/icon-1024.png" > /dev/null
sips -s format jpeg "$work/icon-1024.png" --out "$work/icon.jpg" > /dev/null
sips -s format png "$work/icon.jpg" --out "$iconset/icon-1024.png" > /dev/null
cat > "$catalog/Contents.json" << 'EOF'
{ "info" : { "author" : "xcode", "version" : 1 } }
EOF
cat > "$iconset/Contents.json" << 'EOF'
{
  "images" : [
    { "filename" : "icon-1024.png", "idiom" : "universal",
      "platform" : "ios", "size" : "1024x1024" }
  ],
  "info" : { "author" : "xcode", "version" : 1 }
}
EOF
xcrun actool "$catalog" --compile "$app" --platform "$platform" \
  --minimum-deployment-target "$target" --app-icon AppIcon \
  --target-device iphone --target-device ipad \
  --output-partial-info-plist "$work/icon-info.plist" \
  --errors --warnings > /dev/null
for key in CFBundleIconFile CFBundleIcons "CFBundleIcons~ipad"; do
  /usr/libexec/PlistBuddy -c "Delete :$key" "$app/Info.plist" 2> /dev/null \
    || true
done
/usr/libexec/PlistBuddy -c "Merge $work/icon-info.plist" "$app/Info.plist"

# Launch screen: iOS uses the compiled storyboard. Without a launch screen
# iOS runs the app in a letterboxed compatibility mode.
rm -rf "$app/LaunchScreen.storyboardc"
xcrun ibtool --errors --warnings --output-format human-readable-text \
  --minimum-deployment-target "$target" \
  --target-device iphone --target-device ipad \
  --compile "$app/LaunchScreen.storyboardc" "$storyboard" > /dev/null
# Qt copies the storyboard source as well; only the compiled one is used.
rm -f "$app/LaunchScreen.storyboard"
