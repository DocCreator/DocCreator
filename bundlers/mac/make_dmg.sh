#!/bin/sh
#
# Creates a disk image (dmg) on Mac OS X from the command line.
# usage:
#    make_dmg.sh <volname> <vers> <srcdir>
#
# Where <volname> is the name to use for the mounted image, <vers> is the version
# number of the volume and <srcdir> is where the contents to put on the dmg are.
#
# The result will be a file called <volname>-<vers>.dmg

set -eu

NAME=$1
VERSION=$2
SRC_DIR=$3

DMG=$NAME-$VERSION
TEMP_DMG=pack.temp.dmg

#B: an error left the temporary image attached, and in the current
# directory, where the next run failed, hdiutil create refusing to
# overwrite it. It is detached and removed whatever happens.
device=""
cleanup() {
    if [ -n "${device}" ] ; then
	hdiutil detach "${device}" -force >/dev/null 2>&1 || true
    fi
    rm -f "${TEMP_DMG}"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM

SIZE=$(du -ms "${SRC_DIR}" | cut -f 1)
SIZE=$((SIZE + 20))
hdiutil create -ov -srcfolder "${SRC_DIR}" -volname "${DMG}" -fs HFS+ -fsargs "-c c=64,a=16,e=16" -format UDRW -megabytes ${SIZE} "${TEMP_DMG}"
attached=$(hdiutil attach -readwrite -noverify -noautoopen "${TEMP_DMG}")
device=$(echo "${attached}" | grep -E '^/dev/' | sed 1q | awk '{print $1}')
#B: the volume was taken to be /Volumes/${DMG}, which it is not when a
# volume of that name is already mounted: it is where it was mounted
mount_point=$(echo "${attached}" | grep -E '/Volumes/' | sed 1q | sed 's|.*\(/Volumes/.*\)$|\1|')
volume=$(basename "${mount_point}")

#the layout of the window is set by Finder, which a continuous integration
#runner cannot drive: the AppleEvent would only time out
#B: was ${CI}, which "set -u" refused when CI was not set: the script
# stopped there on every run outside a continuous integration
if [ -z "${CI:-}" ] ; then
#B: the window ended with "eject", after which chmod, then hdiutil detach,
# failed on the volume ejected, and "set -e" stopped the script: it is
# closed, and the volume detached below
#B: a Finder that could not be driven (no permission to control it, no
# session, a sandbox) stopped the script, and no dmg was made: the layout
# is only cosmetic, a warning is enough
if ! echo '
   tell application "Finder"
     tell disk "'${volume}'"
           open
           set current view of container window to icon view
           set toolbar visible of container window to false
           set statusbar visible of container window to false
           set the bounds of container window to {400, 100, 885, 430}
           set theViewOptions to the icon view options of container window
           set arrangement of theViewOptions to not arranged
           set icon size of theViewOptions to 72
           make new alias file at container window to POSIX file "/Applications" with properties {name:"Applications"}
           set position of item "'${DMG}'.app" of container window to {100, 100}
           set position of item "Applications" of container window to {375, 100}
           update without registering applications
           delay 5
           close
     end tell
   end tell
' | osascript ; then
    echo "WARNING: Finder could not lay out the window of the dmg (allow your terminal to control Finder, in System Settings > Privacy & Security > Automation): the dmg is made without it"
fi
fi
chmod -Rf go-w "${mount_point}"
sync
sync
#a Finder window left open on it makes it busy
hdiutil detach "${device}" || hdiutil detach "${device}" -force
device=""
hdiutil convert "${TEMP_DMG}" -ov -format UDZO -imagekey zlib-level=9 -o "${DMG}"
