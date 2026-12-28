#include <stdio.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>

int main(void)
{
    struct wl_display *display = wl_display_create();
    struct wlr_xdg_decoration_manager_v1 *manager = display ? wlr_xdg_decoration_manager_v1_create(display) : NULL;
    unsigned version = manager ? wl_global_get_version(manager->global) : 0;
    printf("[decoration-check] version=%u\n", version);
    if (display)
        wl_display_destroy(display);
    return version != 2;
}
