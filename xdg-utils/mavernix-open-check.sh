#!/bin/sh
# checks that xdg-open hands what it opens to mavernix-open in a mavernix session and nowhere else
# usage: mavernix-open-check.sh XDG_OPEN
xdg_open=$(readlink -f "$1")
[ -x "$xdg_open" ] || { echo "[xdg-open-check] result=fail reason=not_executable path=$1"; exit 1; }
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/data/applications" "$work/config" "$work/system"
cat > "$work/bin/mavernix-open" <<'EOF'
#!/bin/sh
printf '%s\n' "$1" > "$CHECK_DIR/handed"
exit "$OPENER_EXIT"
EOF
cat > "$work/handler" <<'EOF'
#!/bin/sh
printf '%s here=%s\n' "$1" "${MAVERNIX_OPEN_HERE-unset}" > "$CHECK_DIR/opened"
EOF
chmod +x "$work/bin/mavernix-open" "$work/handler"
printf '[Desktop Entry]\nType=Application\nName=Check\nExec=%s %%u\n' "$work/handler" \
    > "$work/data/applications/check-handler.desktop"
printf '[Default Applications]\nx-scheme-handler/mavernixcheck=check-handler.desktop\n' \
    > "$work/config/mimeapps.list"
url=mavernixcheck:one
failed=0

# case name, session desktop, opener exit, open here, path, then what must be handed and opened
check() {
    rm -f "$work/handed" "$work/opened"
    env -i HOME="$work" PATH="$4:$(dirname "$xdg_open"):/usr/bin:/bin" CHECK_DIR="$work" \
        XDG_DATA_HOME="$work/data" XDG_CONFIG_HOME="$work/config" XDG_DATA_DIRS="$work/system" \
        XDG_CURRENT_DESKTOP=wayfire XDG_SESSION_DESKTOP="$2" WAYLAND_DISPLAY=check \
        DBUS_SESSION_BUS_ADDRESS=disabled: OPENER_EXIT="$3" ${5:+MAVERNIX_OPEN_HERE=$5} \
        timeout 20 "$xdg_open" "$url" >"$work/out" 2>&1
    rc=$?
    handed=$(cat "$work/handed" 2>/dev/null || echo none)
    opened=$(cat "$work/opened" 2>/dev/null || echo none)
    if [ "$rc" -ne 0 ] || [ "$handed" != "$6" ] || [ "$opened" != "$7" ]; then
        echo "[xdg-open-check] case=$1 result=fail rc=$rc handed=\"$handed\" opened=\"$opened\"" \
            "want_handed=\"$6\" want_opened=\"$7\" output=\"$(head -c 300 "$work/out")\""
        failed=$((failed + 1))
    fi
}

check handed_over mavernix 0 "$work/bin" "" "$url" none
check opener_refused mavernix 1 "$work/bin" "" "$url" "$url here=unset"
check service_opens_here mavernix 0 "$work/bin" 1 none "$url here=unset"
check other_desktop plasma 0 "$work/bin" "" none "$url here=unset"
check no_opener mavernix 0 "$work/nowhere" "" none "$url here=unset"
if [ -s "$work/out" ]; then
    echo "[xdg-open-check] case=no_opener result=fail output=\"$(head -c 300 "$work/out")\" want_output=\"\""
    failed=$((failed + 1))
fi

[ "$failed" -eq 0 ] || { echo "[xdg-open-check] result=fail failed=$failed cases=5"; exit 1; }
echo "[xdg-open-check] result=pass cases=5"
