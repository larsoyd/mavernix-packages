# wlroots 0.20 patches

## `wlroots-fifo-v1.patch`

Targets `0.20.2`, apply with `git apply` in the source tree.

The first two commits are the core of wlroots merge request 4463 (fifo-v1, by
Sergio Gómez) at `a35a68f6`, without its scene integration, so `struct wlr_scene`
keeps its layout. The other five fix what the merge request misses:

- the public header no longer includes `wlr_scene.h`, which C++ cannot compile
- `set_barrier` or `wait_barrier` after the surface is gone posts `surface_destroyed`
  instead of reading freed memory
- `wait_barrier` is ignored on synchronized subsurfaces, as the protocol says
- a set barrier clears by deadline when no present comes (no output, a screen in
  standby, an output not repainting), at the later of 25 ms and three refreshes
- an update waiting on a barrier also waits for earlier barrier updates still held,
  on an explicit sync fence for example, so fifo order holds under explicit sync

The package adds only the header and three symbols to `libwlroots-0.20.so` and
provides `wlroots0.20-fifo-v1`, which the patched Wayfire depends on.
