#!/bin/bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
# Another output directory and MINGW_CC/MINGW_WINDRES build the probes for
# x86_64 too, e.g. to check the patches from 64-bit applications.
out=${WIN4WINE_PROBES:-$root/.local/bridge}
mkdir -p "$out"
# The probes do not depend on each other: JOBS (default: the number of CPUs)
# compile at once. A failure ends the script at the next compile, or at the end;
# with KEEP_GOING=1 it only says so, for tests/compare-wines.sh.
jobs=${JOBS:-$(nproc)}
compile() {
    while (($(jobs -rp | wc -l) >= jobs)); do wait -n; done
    { compile_one "$@" || failed "$(basename "$1")"; } &
    started+=($!)
}
started=()
failed() { echo "Not built or failed: $1" >&2; [[ ${KEEP_GOING:-} == 1 ]]; }
trap wait EXIT  # so that a failure leaves no half-written files
compile_one() {
    local target=$1 temporary
    shift
    temporary=$(mktemp "$target.XXXXXX")
    if "${MINGW_CC:-i686-w64-mingw32-gcc}" -std=c11 -Wall -Wextra -Werror -O2 \
        "$@" -o "$temporary"; then
        chmod 755 "$temporary"
        mv -f -- "$temporary" "$target"
    else
        rm -f -- "$temporary"
        return 1
    fi
}
# The reference probe can stay open while a new version is built.
# Publish a new inode instead of truncating a PE mapped by Wine.
for name in shellhook title-change wine-restore exit-windows shell-activation shell-layout-sync wine-maximize workarea no-redraw button-size system-menu rebar print-window foreign-icons mono-advance text-vcenter taskbar-fonts nc-context-menu marlett-caption frame-control default-position ui-state screen-capture text-mask; do
    compile "$out/$name-test.exe" -municode "$root/tests/$name.c" -luser32 -lgdi32
done
# 32-bit only: it reads 32-bit loader data (Wine L0080)
[[ ${MINGW_CC:-i686} != *i686* ]] || compile "$out/window-program-test.exe" -municode "$root/tests/window-program.c" -luser32 -lntdll
compile "$out/size-move-snap-test.exe" "$root/tests/size-move-snap.c" -luser32
compile "$out/no-active-window-test.exe" "$root/tests/no-active-window.c" -luser32
compile "$out/file-acl-test.exe" -municode "$root/tests/file-acl.c" -ladvapi32
compile "$out/twain-probe.exe" -municode "$root/tests/twain-probe.c" -luser32
compile "$out/accounts-test.exe" -municode "$root/tests/accounts.c" -ladvapi32 -lnetapi32
compile "$out/accounts-provider-test.exe" -municode "$root/tests/accounts-provider.c" -ladvapi32 -lnetapi32
compile "$out/service-manager-test.exe" "$root/tests/service-manager.c" -ladvapi32
compile "$out/event-log-test.exe" "$root/tests/event-log.c" -ladvapi32
compile "$out/computer-name-test.exe" -municode "$root/tests/computer-name.c" -lnetapi32
compile "$out/toolbar-layout-test.exe" "$root/tests/toolbar-layout.c" -luser32 -lgdi32
compile "$out/stretch-map-test.exe" "$root/tests/stretch-map.c" -lgdi32 -lmsimg32
compile "$out/margin-shrink-test.exe" "$root/tests/margin-shrink.c" -luxtheme -lgdi32 -luser32
compile "$out/part-shrink-test.exe" "$root/tests/part-shrink.c" -luxtheme -lgdi32 -luser32
compile "$out/theme-part-clip-test.exe" "$root/tests/theme-part-clip.c" -luxtheme -lgdi32 -luser32
compile "$out/cached-queries-test.exe" "$root/tests/cached-queries.c" -luser32 -lgdi32
compile "$out/nc-preview-test.exe" "$root/tests/nc-preview.c" -lgdi32 -luser32
compile "$out/theme-sys96-test.exe" -s "$root/tests/theme-sys96.c" -luxtheme -lgdi32 -luser32
compile "$out/window-metrics-dpi-test.exe" -s "$root/tests/window-metrics-dpi.c" -ladvapi32 -lgdi32 -luser32
compile "$out/text-wrap-test.exe" "$root/tests/text-wrap.c" -lgdi32 -luser32
compile "$out/text-underline-test.exe" -municode "$root/tests/text-underline.c" -lgdi32 -luser32
compile "$out/foreground-focus-test.exe" -mwindows "$root/tests/foreground-focus.c" -luser32
compile "$out/alt-tab-test.exe" -municode "$root/tests/alt-tab.c" -luser32
compile "$out/console-scroll-test.exe" "$root/tests/console-scroll.c"
compile "$out/console-link-test.exe" "$root/tests/console-link.c" -lole32 -luuid -lshell32 -lgdi32 -luser32
compile "$out/console-frame-test.exe" "$root/tests/console-frame.c" -municode -lgdi32 -luser32
compile "$out/show-cursor-test.exe" "$root/tests/show-cursor.c" -luser32 -lgdi32
compile "$out/midi-synth-test.exe" "$root/tests/midi-synth.c" -lwinmm
compile "$out/mapi-default-test.exe" "$root/tests/mapi-default.c" -ladvapi32
# Run it as startmenu.exe, which gets XP's shell32 in the prefix
compile "$out/send-to-test.exe" -municode "$root/tests/send-to.c" -lole32 -lshell32 -luuid -luser32
compile "$out/ipx-test.exe" "$root/tests/ipx.c" -lws2_32
# The mstask.h of MinGW has the documented API (Task Scheduler 1.0).
compile "$out/scheduled-tasks-test.exe" "$root/tests/scheduled-tasks.c" -lole32 -luuid -ladvapi32
compile "$out/directplay-test.exe" "$root/tests/directplay.c" -lole32 -luser32
compile "$out/camera-test.exe" "$root/tests/camera.c" -lole32 -loleaut32 -lstrmiids
compile "$out/wia-test.exe" "$root/tests/wia.c" -lole32 -loleaut32 -luuid -luser32
compile "$out/wia-needs-test.exe" "$root/tests/wia-needs.c" -lole32 -loleaut32 -luuid -ladvapi32
compile "$out/bluetooth-radio-test.exe" "$root/tests/bluetooth-radio.c" -lbthprops
compile "$out/bluetooth-service-test.exe" "$root/tests/bluetooth-service.c" -lbthprops
compile "$out/bluetooth-services-test.exe" "$root/tests/bluetooth-services.c" -lbthprops
compile "$out/bluetooth-auth-test.exe" "$root/tests/bluetooth-auth.c" -lbthprops
compile "$out/alpha-blend-test.exe" "$root/tests/alpha-blend.c" -lgdi32
compile "$out/part-black-test.exe" "$root/tests/part-black.c" -luxtheme -lgdi32 -luser32
compile "$out/notify-icon-test.exe" "$root/tests/notify-icon.c" -luxtheme -lshell32 -lgdi32 -luser32
compile "$out/tray-blink-test.exe" "$root/tests/tray-blink.c" -lshell32 -lgdi32 -luser32
compile "$out/nonclient-metrics-test.exe" "$root/tests/nonclient-metrics.c" -luser32
compile "$out/edit-scrollbar-test.exe" -municode "$root/tests/edit-scrollbar.c" -luser32 -lgdi32
compile "$out/notification-balloon-test.exe" "$root/tests/notification-balloon.c" -lshell32 -luser32
compile "$out/theme-threads-test.exe" "$root/tests/theme-threads.c" -luxtheme -lgdi32 -luser32
compile "$out/menu-layout-test.exe" "$root/tests/menu-layout.c" -luser32 -lgdi32
compile "$out/menu-separator-test.exe" "$root/tests/menu-separator.c" -luser32
compile "$out/menu-height-test.exe" "$root/tests/menu-height.c" -lgdi32 -luser32
compile "$out/menu-theme-layout-test.exe" -municode -mwindows "$root/tests/menu-theme-layout.c" -lgdi32 -luser32
compile "$out/status-height-test.exe" -municode -mwindows "$root/tests/status-height.c" -lcomctl32 -lgdi32 -luser32
compile "$out/treeview-draw-text-test.exe" -municode "$root/tests/treeview-draw-text.c" -lcomctl32 -lgdi32 -luser32
compile "$out/tab-focus-test.exe" -municode -mwindows "$root/tests/tab-focus.c" -lcomctl32 -lgdi32 -luser32
compile "$out/trackbar-size-test.exe" -municode -mwindows "$root/tests/trackbar-size.c" -lcomctl32 -lgdi32 -luser32
compile "$out/listview-layout-test.exe" -municode -mwindows "$root/tests/listview-layout.c" -lcomctl32 -luxtheme -lgdi32 -luser32
compile "$out/msgbox-layout-test.exe" -municode -mwindows "$root/tests/msgbox-layout.c" -luser32
compile "$out/theme-part-sizes-test.exe" -municode "$root/tests/theme-part-sizes.c" -luxtheme -lgdi32 -luser32
compile "$out/rebar-bands-test.exe" -municode "$root/tests/rebar-bands.c" -luser32
compile "$out/number-format-test.exe" -municode "$root/tests/number-format.c"
compile "$out/jet-test.exe" -municode "$root/tests/jet.c" -lole32 -loleaut32 -luuid
compile "$out/notify-broadcast-test.exe" -municode "$root/tests/notify-broadcast.c" -luser32
compile "$out/dm-reposition-test.exe" -municode "$root/tests/dm-reposition.c" -luser32
compile "$out/screen-saver-test.exe" "$root/tests/screen-saver.c" -luser32 -ladvapi32
compile "$out/stat-lx-probe-test.exe" -municode "$root/tests/stat-lx-probe.c"
compile "$out/shell-item-images-test.exe" -municode "$root/tests/shell-item-images.c" -lshell32 -lole32 -luuid -lgdi32
compile "$out/nc-activate-flash-test.exe" "$root/tests/nc-activate-flash.c" -lopengl32 -lgdi32 -luser32
compile "$out/wallpaper-style-test.exe" -municode "$root/tests/wallpaper-style.c" -luser32 -lgdi32 -ladvapi32
compile "$out/wizard-title-test.exe" -municode "$root/tests/wizard-title.c" -lcomctl32 -luser32
compile "$out/start-page-test.exe" "$root/tests/start-page.c" -lcomctl32 -luser32
compile "$out/richedit-face-test.exe" -municode "$root/tests/richedit-face.c" -lgdi32 -luser32
compile "$out/propsheet-actctx-test.exe" -municode "$root/tests/propsheet-actctx.c" -luser32 -lkernel32
compile "$out/msxml-load-dispatch-test.exe" -municode "$root/tests/msxml-load-dispatch.c" -lole32 -loleaut32
compile "$out/std-accessible-proxy-test.exe" -municode "$root/tests/std-accessible-proxy.c" -loleacc -lole32 -loleaut32 -luser32
compile "$out/unc-zone-test.exe" -municode "$root/tests/unc-zone.c" -lurlmon -lole32
compile "$out/caption-ncactivate-test.exe" "$root/tests/caption-ncactivate.c" -lgdi32 -luser32
compile "$out/cleartype-test.exe" -municode "$root/tests/cleartype.c" -luser32 -lgdi32 -ladvapi32
compile "$out/icon-alpha-test.exe" "$root/tests/icon-alpha.c" -luser32 -lgdi32
compile "$out/gl-perf-test.exe" "$root/tests/gl-perf.c" -lopengl32 -lgdi32 -luser32
compile "$out/saver-preview-test.exe" "$root/tests/saver-preview.c" -luser32
compile "$out/gl-child-test.exe" "$root/tests/gl-child.c" -lopengl32 -lgdi32 -luser32
compile "$out/direct-drawing-test.exe" "$root/tests/direct-drawing.c" -lopengl32 -lgdi32 -luser32
compile "$out/open-folders-test.exe" "$root/tests/open-folders.c" -lshell32 -lole32
compile "$out/shown-file-system-test.exe" -municode "$root/tests/shown-file-system.c"
compile "$out/replace-attributes-test.exe" "$root/tests/replace-attributes.c"
compile "$out/hung-window-test.exe" -municode "$root/tests/hung-window.c" -luser32 -lgdi32
# NtCurrentTeb() reads %gs:0x30, which GCC takes for a read near address zero.
compile "$out/gs-base-test.exe" -Wno-unused-parameter -Wno-array-bounds "$root/tests/gs-base.c"
compile "$out/region-child-paint-test.exe" "$root/tests/region-child-paint.c" -lgdi32 -luser32
compile "$out/oem-font-test.exe" "$root/tests/oem-font.c" -lgdi32 -luser32
compile "$out/clip-exit-test.exe" "$root/tests/clip-exit.c" -luser32 -lgdi32
compile "$out/shreg-set-path-test.exe" "$root/tests/shreg-set-path.c" -lshlwapi -ladvapi32
compile "$out/netdrive-test.exe" "$root/tests/netdrive.c" -lmpr -ladvapi32
compile "$out/netbrowse-test.exe" "$root/tests/netbrowse.c" -lmpr
compile "$out/netfolders-test.exe" "$root/tests/netfolders.c" -lmpr -ladvapi32
compile "$out/net-providers-test.exe" -municode "$root/tests/net-providers.c" -lmpr -ladvapi32
compile "$out/net-provider-a.dll" -shared -Wl,--kill-at -DNAME='"a"' "$root/tests/net-providers.c"
compile "$out/net-provider-b.dll" -shared -Wl,--kill-at -DNAME='"b"' "$root/tests/net-providers.c"
compile "$out/url-unknown-protocol-test.exe" -municode "$root/tests/url-unknown-protocol.c" -lurlmon -lole32 -luuid
compile "$out/netshare-test.exe" "$root/tests/netshare.c" -lnetapi32 -ladvapi32 -lole32 -loleaut32
compile "$out/inherit-source-test.exe" "$root/tests/inherit-source.c" -ladvapi32
compile "$out/home-rights-test.exe" -municode "$root/tests/home-rights.c" -ladvapi32
compile "$out/msi-descriptor-test.exe" -municode "$root/tests/msi-descriptor.c" -ladvapi32
compile "$out/surrogate-test.exe" "$root/tests/surrogate.c" -lole32 -luuid -ladvapi32
compile "$out/class-probe.exe" -municode "$root/prefix/class-probe.c" -lole32 -luuid

compile "$out/display-test.exe" -s "$root/tests/display.c" -luxtheme -lgdi32
compile "$out/dpi-metrics-test.exe" -s "$root/tests/dpi-metrics.c" -luxtheme -lcomctl32 -lgdi32 -luser32
compile "$out/char-widths-dpi-test.exe" -s "$root/tests/char-widths-dpi.c" -lgdi32 -luser32
compile "$out/text-bits-dpi-test.exe" -s "$root/tests/text-bits-dpi.c" -lgdi32 -luser32
compile "$out/caption-glyph-dpi-test.exe" -s "$root/tests/caption-glyph-dpi.c" -luxtheme -lgdi32 -luser32

for name in start-button start-sizing start-metrics theme-font theme-text-shadow theme-metrics classic-fonts font-profile taskbar-background clock-theme scrollbar-theme rebar-theme rebar-gripper rebar-tail reference-metrics shell-layout caption-text nonclient-caption caption-icons gradient-clip halftone-clip clock-metrics clock-pixels taskbar-text theme-part-pixels window-theme-empty theme-props resource-languages theme-parent-background; do
    compile "$out/$name-test.exe" -municode "$root/tests/$name.c" -luxtheme -lgdi32
done

compile "$out/shell-names-test.exe" -municode "$root/tests/shell-names.c" -ladvapi32
compile "$out/desktop-icons.exe" -municode "$root/tests/desktop-icons.c" -ladvapi32 -lshell32
compile "$out/file-icons-test.exe" -municode "$root/tests/file-icons.c" -lshell32 -lole32 -ladvapi32
compile "$out/desktop-items-test.exe" -municode "$root/tests/desktop-items.c" -luser32 -lshell32 -lshlwapi -lole32 -luuid
compile "$out/text-widths-test.exe" -municode "$root/tests/text-widths.c" -lgdi32 -luser32
compile "$out/folder-icons-test.exe" -municode "$root/tests/folder-icons.c" -lshell32 -lole32 -luuid
compile "$out/desktop-menu-test.exe" -municode "$root/tests/desktop-menu.c" -lshell32 -lole32 -luuid -ladvapi32 -luser32
compile "$out/recycle-test.exe" -municode "$root/tests/recycle.c" -lshell32 -lshlwapi -lole32 -luuid -ladvapi32
compile "$out/hotplug-probe.exe" "$root/tests/hotplug-probe.c" -luser32 -lshell32
compile "$out/security-time-test.exe" -municode "$root/tests/security-time.c" -ladvapi32
compile "$out/reg-dump-test.exe" -municode "$root/tests/reg-dump.c" -ladvapi32
compile "$out/string-id-test.exe" -municode "$root/tests/string-id.c"
compile "$out/ole-clipboard-thread-test.exe" "$root/tests/ole-clipboard-thread.c" -lole32
compile "$out/uniscribe-thread-test.exe" "$root/tests/uniscribe-thread.c" -lusp10 -lgdi32
compile "$out/transparent-shrink-test.exe" -municode "$root/tests/transparent-shrink.c" -lmsimg32 -lgdi32

compile "$out/nonclient-theme-test.exe" -municode "$root/tests/nonclient-theme.c" -luxtheme -lgdi32

# Its manifest names no architecture, so it serves the 64-bit build too.
"${MINGW_WINDRES:-i686-w64-mingw32-windres}" -I "$root/tests" \
    "$root/tests/windows-folder-comctl32.rc" "$out/windows-folder-comctl32-res.o"
compile "$out/windows-folder-comctl32-test.exe" -municode \
    "$root/tests/windows-folder-comctl32.c" "$out/windows-folder-comctl32-res.o" -lcomctl32 -luser32

compile "$out/volume-name-test.exe" "$root/tests/volume-name.c"
# 32-bit only, as our IMAPI server's proxies are; the interfaces come from the widl of our Wine install (bridge-wm/build.sh)
wine=$root/.local/wine-install
if [[ ${MINGW_CC:-i686} == *i686* && -x $wine/bin/widl ]]; then
    mkdir -p "$out/imapi"
    for made in '-h -o imapi.h' '-u -o imapi_i.c'; do
        # shellcheck disable=SC2086
        (cd "$out/imapi" && "$wine/bin/widl" -m32 --win32 -I"$wine/include/wine/windows" $made "$root/xp-explorer/helpers/imapi.idl")
    done
    compile "$out/imapi-test.exe" -std=gnu11 -municode -I"$out/imapi" "$root/tests/imapi.c" "$out/imapi/imapi_i.c" \
        -lole32 -loleaut32 -lshlwapi -luuid
fi
"${MINGW_WINDRES:-i686-w64-mingw32-windres}" "$root/tests/version-index.rc" "$out/version-index-res.o"
"${MINGW_WINDRES:-i686-w64-mingw32-windres}" "$root/tests/class-small-icon.rc" "$out/class-small-icon-res.o"
compile "$out/class-small-icon-test.exe" -municode "$root/tests/class-small-icon.c" "$out/class-small-icon-res.o" -lgdi32 -luser32
compile "$out/perm-layers-test.exe" -municode "$root/tests/perm-layers.c" -ladvapi32
compile "$out/version-index-test.exe" -municode "$root/tests/version-index.c" "$out/version-index-res.o"
compile "$out/compat-version-test.exe" -municode "$root/tests/compat-version.c" -ladvapi32
compile "$out/compat-desktop-test.exe" -municode "$root/tests/compat-desktop.c" -ladvapi32 -lgdi32 -luser32
compile "$out/disable-themes-test.exe" -municode "$root/tests/disable-themes.c" -ladvapi32 -lgdi32 -luser32 -luxtheme
compile "$out/colors-256-test.exe" -municode "$root/tests/colors-256.c" -ladvapi32 -lgdi32 -luser32 -lddraw -ldxguid
compile "$out/d3d-renderer-test.exe" "$root/tests/d3d-renderer.c" "$root/tests/d3d-renderer-8.c" "$root/tests/d3d-renderer-9.c" \
    -lddraw -ld3d9 -ld3d11 -ldxguid -lopengl32 -lgdi32 -luser32
compile "$out/soft-draw-test.exe" -municode "$root/tests/soft-draw.c" -ladvapi32 -ldxguid -luser32
case ${MINGW_CC:-} in  # 64-bit only
    x86_64*) compile "$out/cpu-v2-test.exe" -Wno-array-bounds "$root/tests/cpu-v2.c" ;;
esac
compile "$out/d2d-effect-object-test.exe" "$root/tests/d2d-effect-object.c" -ld2d1 -ld3d11 -ldxguid -luuid

compile "$out/print-jobs-test.exe" "$root/tests/print-jobs.c" -lwinspool
compile "$out/print-changes-test.exe" "$root/tests/print-changes.c" -lwinspool
compile "$out/print-list-test.exe" "$root/tests/print-list.c"
compile "$out/cursor-while-drawing-test.exe" "$root/tests/cursor-while-drawing.c" -lgdi32 -luser32
compile "$out/caption-change-test.exe" "$root/tests/caption-change.c" -lgdi32 -luser32
compile "$out/drag-trouble-test.exe" "$root/tests/drag-trouble.c" -lgdi32 -luser32
compile "$out/task-titles-test.exe" "$root/tests/task-titles.c" -municode -luser32

# Synthetic strings exercise the source parser without reading theme assets.
python3 "$root/tests/font_parser.py" || failed font_parser.py

# Self-authored activation manifest selects the public v6 Button API on XP.
"${MINGW_WINDRES:-i686-w64-mingw32-windres}" -I "$root/tests" \
    "$root/tests/classic-start-sizing.rc" "$out/classic-start-sizing-res.o"
compile "$out/classic-start-sizing-test.exe" -municode \
    "$root/tests/classic-start-sizing.c" "$out/classic-start-sizing-res.o" \
    -luxtheme -lcomctl32 -lgdi32
compile "$out/listview-positions-test.exe" "$root/tests/listview-positions.c" -lcomctl32
compile "$out/agent-frame-test.exe" "$root/tests/agent-frame.c" -luser32 -lgdi32 -lmsimg32
compile "$out/region-create-test.exe" "$root/tests/region-create.c" -lgdi32
compile "$out/caret-owner-test.exe" "$root/tests/caret-owner.c" -luser32
compile "$out/size-grip-test.exe" "$root/tests/size-grip.c" -luser32 -lgdi32
compile "$out/ncm-frames-test.exe" -municode "$root/tests/ncm-frames.c" -luser32
compile "$out/caption-button-widths-test.exe" "$root/tests/caption-button-widths.c" -luxtheme -lgdi32 -luser32 -ladvapi32 \
    -Wl,--major-subsystem-version,6,--minor-subsystem-version,1
compile "$out/tool-window-caption-test.exe" "$root/tests/tool-window-caption.c" -luxtheme -lgdi32 -luser32 \
    -Wl,--major-subsystem-version,4,--minor-subsystem-version,0
compile "$out/frame-hit-test-test.exe" "$root/tests/frame-hit-test.c" -luxtheme -lgdi32 -luser32 \
    -Wl,--major-subsystem-version,4,--minor-subsystem-version,0
compile "$out/stretch-centres-test.exe" "$root/tests/stretch-centres.c" -lgdi32
compile "$out/setupapi-delreg-test.exe" "$root/tests/setupapi-delreg.c" -lsetupapi -luser32 -ladvapi32
compile "$out/registry-saved-test.exe" "$root/tests/registry-saved.c" -ladvapi32
compile "$out/xmllite-utf16-test.exe" "$root/tests/xmllite-utf16.c" -lxmllite -lole32 -luuid
compile "$out/many-apartments-test.exe" "$root/tests/many-apartments.c" -lole32 -luuid
compile "$out/embedded-interface-test.exe" "$root/tests/embedded-interface.c" -lrpcrt4 -lole32 -luuid
compile "$out/browser-host-test.exe" "$root/tests/browser-host.c" -lurlmon -lole32 -loleaut32 -luuid -luser32 -ladvapi32
compile "$out/system-stores-test.exe" "$root/tests/system-stores.c" -lcrypt32 -ladvapi32
compile "$out/dsa-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers -Wno-cast-function-type "$root/tests/dsa.c"
compile "$out/graph-callback-test.exe" -Wno-unused-parameter "$root/tests/graph-callback.c" -lole32 -loleaut32 -lstrmiids -luuid
# 32-bit only: the registers around a 32-bit window procedure (Wine U0058)
[[ ${MINGW_CC:-i686} != *i686* ]] || compile "$out/callback-context-test.exe" -municode -Wno-unused-parameter -std=gnu11 "$root/tests/callback-context.c" -luser32
compile "$out/shell-counters-test.exe" "$root/tests/shell-counters.c"
compile "$out/find-file-names-test.exe" "$root/tests/find-file-names.c"
compile "$out/scroll-bar-repaint-test.exe" "$root/tests/scroll-bar-repaint.c" -lgdi32 -luser32
compile "$out/transparent-blt-targets-test.exe" "$root/tests/transparent-blt-targets.c" -lgdi32 -luser32
compile "$out/font-cache-test.exe" "$root/tests/font-cache.c" -municode -lgdi32 -luser32
compile "$out/remembered-answers-test.exe" "$root/tests/remembered-answers.c" -luser32 -ladvapi32
compile "$out/thread-stacks-test.exe" "$root/tests/thread-stacks.c"
compile "$out/task-manager-windows-test.exe" "$root/tests/task-manager-windows.c"
compile "$out/suspend-while-calling-test.exe" "$root/tests/suspend-while-calling.c"
compile "$out/read-terminate-test.exe" "$root/tests/read-terminate.c" -lurlmon -lole32 -luuid
compile "$out/mime-filter-test.exe" "$root/tests/mime-filter.c" -lurlmon -lole32 -luuid
compile "$out/drop-effects-test.exe" "$root/tests/drop-effects.c" -lole32 -luuid
compile "$out/static-face-colour-test.exe" "$root/tests/static-face-colour.c" -lcomctl32 -lgdi32 -luser32
compile "$out/menu-owner-draw-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/menu-owner-draw.c" -lcomctl32 -lgdi32 -luser32
compile "$out/minimized-menu-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/minimized-menu.c" -luser32
compile "$out/richedit-repaint-test.exe" "$root/tests/richedit-repaint.c" -luser32 -lgdi32
compile "$out/track-mouse-leave-test.exe" "$root/tests/track-mouse-leave.c" -luser32 -lgdi32

# Upstream's probes of the second half of 2026-12: the console, context help, registry, COM and window data (Wine U0104 to U0137)
compile "$out/console-clipboard-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/console-clipboard.c" -luser32
compile "$out/console-find-scroll-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/console-find-scroll.c" -luser32
compile "$out/link-blocks-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/link-blocks.c" -lole32 -luuid
compile "$out/raster-charset-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/raster-charset.c" -lgdi32
compile "$out/context-help-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers -municode -mwindows "$root/tests/context-help.c" -luser32
compile "$out/richedit-lines-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers -municode -mwindows "$root/tests/richedit-lines.c" -luser32 -lgdi32
compile "$out/control-chars-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/control-chars.c" -lgdi32
compile "$out/classes-root-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/classes-root.c" -ladvapi32 -lole32 -luuid
compile "$out/path-valid-char-test.exe" "$root/tests/path-valid-char.c"
compile "$out/registry-values-list-test.exe" "$root/tests/registry-values-list.c" -ladvapi32
compile "$out/registry-values-by-name-test.exe" -Wno-missing-field-initializers "$root/tests/registry-values-by-name.c" -ladvapi32 -lntdll
compile "$out/thread-token-test.exe" -Wno-unused-parameter -Wno-missing-field-initializers "$root/tests/thread-token.c" -ladvapi32
compile "$out/window-order-test.exe" -municode "$root/tests/window-order.c" -luser32
compile "$out/handle-groups-test.exe" -municode "$root/tests/handle-groups.c" -luser32
compile "$out/paint-visible-test.exe" "$root/tests/paint-visible.c" -lgdi32 -luser32
compile "$out/visible-region-changes-test.exe" "$root/tests/visible-region-changes.c" -lgdi32 -luser32
compile "$out/com-server-start-test.exe" "$root/tests/com-server-start.c" -lole32 -luuid -ladvapi32
compile "$out/dll-overrides-change-test.exe" "$root/tests/dll-overrides-change.c"

for pid in "${started[@]}"; do wait "$pid"; done
