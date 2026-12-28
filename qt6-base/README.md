# Qt Base patches

## `qt6-base-lowtimer.patch`

Changes the default animation timer interval from 16 ms to 4 ms. The patch
applies to Qt Base 6.11.2 and 6.12.0. Shorter intervals can increase wakeups;
this does not force a display or compositor refresh rate.

## `qt6-base-window-selection.patch`

Lets item views of named classes keep their selected look while their window
is active, as a side bar does, instead of only while they hold the keyboard
focus. The classes are listed, comma separated, in the environment variable
`QT_WINDOW_SELECTION_VIEWS`, for example `KFilePlacesView,KateFileTree`, and
subclasses count. Without the variable nothing changes. Comes with a test in
`tst_qabstractitemview`. Applies to Qt Base 6.12.0.

## `qt6-base-drag-hotspot.patch`

On Wayland a drag icon hangs from its top left corner instead of its hot spot
when the icon is drawn before the drag starts, since the hot spot waited for a
buffer attach that never came. The offset is now sent with a commit of its own
when the icon is already drawn and the compositor supports `wl_surface.offset`.
Applies to Qt Base 6.12.0.

## `qt6-base-timeline-interval.patch`

Gives `QTimeLine` a default step of 4 ms instead of 40 ms, to match the 4 ms
animation timer. `QTimeLine` runs its own timer, so the lowtimer patch does not
reach it, and widgets built on it, such as KDE's collapsible group boxes, slid
at 25 frames a second. A timeline that sets its own interval keeps it.
Applies to Qt Base 6.12.1.

## `qt6-base-scale-below-one.patch`

On Wayland Qt never draws a window at a scale below 1: on a screen at 0.75 it
draws at 1 and the compositor shrinks the picture. This lets painted (widget)
windows take the screen's own scale, so their text and lines land on its pixels.
Scene graph windows keep the floor, and `QT_WAYLAND_NO_SCALE_BELOW_ONE=1`
restores it everywhere. Applies to Qt Base 6.12.1.

## `qt6-base-smooth-shrink.patch`

A picture made for scale 1 that is drawn onto a device scaled below 1 is
shrunk, and the software painter's fast path does that by dropping rows and
columns, which shows as jagged icons. Such a picture is now smoothed into the
whole pixels it lands on. Pictures already made for the device's scale,
enlarged pictures and devices at 1 or above are untouched. Checked by
`qt6-base-shrink-test.cpp` in the package's check. Applies to Qt Base 6.12.1.

## Applying

From a pristine Qt Base source root:

```sh
patch -Np1 < /path/to/qt6-base-lowtimer.patch
```

For Arch packaging, list the patch in source=(), apply it in prepare(),
preserve the existing downstream patches and refresh sums with updpkgsums.
Build with `makepkg`; it does not install the result.
