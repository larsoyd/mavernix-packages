# Wayfire patches

## `preferred-scale-round-up.patch`

Targets `v0.11.0`.

Wayfire passes the output's float scale to `wlr_surface_set_preferred_buffer_scale`,
which takes an integer. A scale below 1 truncates to 0 and wlroots aborts the
compositor with `Assertion 'scale > 0' failed`. The patch rounds the value up.

## `wayfire-fifo-v1.patch`

Targets `v0.11.0` and needs `wlroots0.20` with `wlroots0.20/wlroots-fifo-v1.patch`.

Creates the `wp_fifo_manager_v1` global and tells each surface's fifo object which
output's refresh clears its barrier: the surface's primary output, or none while it
is not shown. A surface that binds fifo after it is shown gets its output at once.
The meson option `fifo_v1` (feature, `auto`) fails the build when wlroots lacks the
implementation, Arch's `arch-meson` makes it required. SDL3 uses the global to pick
native Wayland over XWayland.

## `grid-keep-fullscreen.patch`

Targets `v0.11.0`.

When the workarea changes, grid fits every view in a slot to it again, and a
maximized view counts as one. The fitting clears the fullscreen state, so a
maximized window lost fullscreen as soon as a panel or dock changed its
exclusive zone, for example a dock that hides itself over fullscreen windows.
The patch skips fullscreen views there. Grid already fits a view back into its
slot when it leaves fullscreen.

## `xwayland-keep-scale-until-redraw.patch`

Targets `v0.11.0`.

With `workarounds/force_xwayland_scaling`, an X11 window is drawn at its output's
scale and its X size follows that scale. When the window moves to an output with
another scale, Wayfire set the new scale on the surface at once, while it still
showed the buffer drawn for the old one. For a frame or more the window showed
33% too large going from scale 1 to 0.75, and 25% too small going back. The
patch keeps the old scale until the client commits a buffer at the X size asked
for, then switches scale and buffer together.

## `resize-wait-for-setup.patch`

Targets `v0.11.0`. Upstream master still has the same order.

The resize plugin takes its input grab before it records which view it resizes.
Taking the grab sends pointer leave to the surface under the cursor, and a surface
holding a locked pointer with a cursor hint, as games under Xwayland do, warps the
cursor there. That warp sends motion to the new grab at once: with no earlier
resize the view is null and the compositor segfaults, after an earlier resize the
previous window gets resized by the jump. The patch clears the view before the
grab and ignores motion until the resize is set up.

## `resize-marks-resizing.patch`

Targets `v0.11.0`. Upstream master does not send the resizing state either.

A client may take a configured size only while it is told that a resize goes on, as
Wine does. The plugin says so from the grab on. The end goes into the same
transaction as the last size and is sent once that is applied: sent at the release
it overtook the last size, and a Notepad++ let go in full motion stayed up to 50 px
short. A resize of the same window that began meanwhile keeps its mark.

## `hidden-cursor-keeps-request.patch`

Targets `v0.11.0`. Upstream master drops the requests the same way.

While something hides the cursor (`hide_cursor()`, also touchscreen mode), core
throws away every cursor a client asks for, by surface or by shape, and showing
it again always puts up the arrow. A text field then has an arrow over it until
the pointer leaves and enters again, and a program that blanked its own cursor
gets one. The patch remembers the last cursor asked for, by a name or a surface,
whether or not it is hidden, and shows that one when the hiding ends. A surface
that is destroyed meanwhile is forgotten.

## `refused-buffer-keeps-drawing.patch`

Targets `v0.11.0`. Upstream master allocates the same way.

When the GPU refuses a buffer, `auxilliary_buffer_t::allocate` had already freed
the old one and left none, and blur, like every transformer, then drew to a null
buffer: a segfault, or an assert that ends the compositor. Blur asks for a new
size whenever its damage changes size, so it meets a refusal first. The patch
asks for the new buffer before letting go of the old one and keeps the old one
when refused. A first buffer that is refused is replaced by one shared pixel made
at the first allocation. Blur checks each of its three allocations and draws the
view without blur for that frame. Every failed frame asks again, so blur and
detail return by themselves.

## `drag-outlives-origin.patch`

Targets `v0.11.0`. Upstream master forces the release the same way.

When the window a drag began on is unmapped, Wayfire drops the pointer grab and
sends a forced button release to it. wlroots reads that release as the drop, so
the drag ended at once with no target. Chrome hides the window of a dragged tab
for the length of the drag when the compositor has no toplevel drag protocol, so
a window's only tab could never be moved into another window: it was hidden,
the drag was cancelled within a millisecond and the window came back elsewhere.
The patch keeps such a drag alive with no grabbed node, hands it to the next
surface the pointer enters, and gives wlroots the real release when the button
comes up over nothing or a plugin takes the pointer.

## `drag-follows-window.patch`

Targets `v0.11.0`, replaces the earlier drag-keeps-scale patch.

A dragged window is drawn by an overlay on every output, so its surfaces entered
every output and took the highest scale: each drag of a window on a 0.75 screen
switched it to scale 1 at the press and back at the drop, and Firefox showed a
frame of page content a third too large or too small each time. Crossing outputs
also took the keyboard away, so the window turned inactive mid-drag. The patch
tells a dragged window's surfaces only the outputs the window covers, placed from
the pointer and the grab point fixed at drag start, gives a toplevel the scale of
the output under its centre at rest and while dragged, and lets the overlay keep
the keyboard on the active dragged window, as KWin does.

## `xwayland-root-cursor.patch`

Targets `v0.11.0`.

Wayfire gives Xwayland its root cursor once, when Xwayland is ready, from the
cursor theme at scale 1. The theme is loaded at a scale only when a cursor is first
shown, so with the pointer hidden at start nothing was loaded yet, the lookup came
back empty and X kept its own cross. Every X11 window that sets no cursor, such as
the gaps in Audacity's tool bar, then showed that cross. A theme change also never
reached Xwayland. The patch loads the theme at scale 1 before the lookup and sets
the root cursor again after each config reload.

## `minimize-hint-other-output.patch`

Targets `v0.11.0`.

A panel sets a window's minimize target with foreign-toplevel's `set_rectangle`,
relative to one of its own surfaces. When that surface was on another output than
the window, Wayfire logged "Minimize hint set to surface on a different output"
and kept the box relative to the panel's output. Effects read it relative to the
window's output, so they aimed one screen width off, and a dock that sends its
places often filled the log. The patch moves the box into the window's output
and keeps it in layout coordinates inside the view, so it stays right when the
window later moves to another output.

## `animate-empty-type-none.patch`

Targets `v0.11.0`. Upstream commit `04a5555e75` (#3132), drop it once a release
has it.

A window that no `enabled_for` or effect rule names left the effect name empty,
and animate logged `Unknown animation type: ""` for each such window. The patch
starts the name as `none`.

## `kde-appmenu-before-map.patch`

Targets `v0.11.0`.

Qt sends a window's global menu address on the kde appmenu protocol before the
surface has its xdg role. Wayfire found no view for the surface yet, logged
"Could not get view" and dropped the address, so a client that sends it once had
no global menu. The patch keeps the address with the appmenu object and gives it
to the view when it maps.

## `xdg-activation-name-client.patch`

Targets `v0.11.0`.

Wayfire refuses an activation token made without an input serial and the focus
request that uses it, as it should, but its log lines named neither program. The
patch adds the app id and pid of the surface behind the token and behind the
request, so a refused raise can be traced to the program that asked.

## `xdg-activation-before-map.patch`

Targets `v0.11.0`, after `xdg-activation-name-client.patch`.

A program started by a click, such as Gwenview or Kate opened from the desktop,
activates its new window with the click's token before the window has drawn.
Wayfire asked to focus a view that had no surface to focus, logged "Attempting to
give focus to a view without focus surface!" and dropped the request. The window
still got the focus when it mapped, which Wayfire does for every new window. The
patch leaves the request to the map.

## `xdg-activation-refused-asks.patch`

Targets `v0.11.0`, after `xdg-activation-before-map.patch`.

Wayfire drops a focus request it refuses and only writes it to the log. X11 programs
can set their urgency hint instead, a Wayland program has nothing else to ask with.
The patch reports a refused request the way Wayfire reports that hint, as a change of
hints that demands attention, so a dock can bounce the icon. A window already in front
and one that has not drawn yet are left out.

## `steam-page-resize.patch`

Targets `v0.11.0`, after `xwayland-keep-scale-until-redraw.patch`.

Steam draws its page in an X11 window put inside its own, and passes a new size on
to it only about every 100 ms. While the window was dragged larger, the new part was
see-through and then black until the page caught up. The patch gives the page window
its size together with the outer one, and keeps the old picture until the new part
holds something other than black. It waits no longer than any resize does, and stops
waiting for a page that stays black there. Only windows of class `steam` from
`steamwebhelper` are touched.
