#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <wayland-client.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_seat.h>
#include "primary-selection-client.h"

static struct wl_display *server, *client;
static struct wlr_seat *seat;
static struct wl_seat *client_seat;
static struct wl_data_device_manager *copies;
static struct zwp_primary_selection_device_manager_v1 *primaries;
static struct wl_data_device *copy_device;
static struct zwp_primary_selection_device_v1 *primary_device;

static void set_copy(struct wl_listener *listener, void *data)
{
    struct wlr_seat_request_set_selection_event *event = data;
    wlr_seat_set_selection(seat, event->source, event->serial);
}

static void set_primary(struct wl_listener *listener, void *data)
{
    struct wlr_seat_request_set_primary_selection_event *event = data;
    wlr_seat_set_primary_selection(seat, event->source, event->serial);
}

static void pump(void)
{
    for (int i = 0; i < 5; i++) {
        wl_display_flush(client);
        wl_event_loop_dispatch(wl_display_get_event_loop(server), 0);
        wl_display_flush_clients(server);
        while (wl_display_prepare_read(client))
            wl_display_dispatch_pending(client);
        struct pollfd ready = {wl_display_get_fd(client), POLLIN, 0};
        if (poll(&ready, 1, 10) > 0)
            wl_display_read_events(client);
        else
            wl_display_cancel_read(client);
        wl_display_dispatch_pending(client);
    }
}

static void global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    if (!strcmp(interface, wl_seat_interface.name))
        client_seat = wl_registry_bind(registry, name, &wl_seat_interface, 5);
    else if (!strcmp(interface, wl_data_device_manager_interface.name))
        copies = wl_registry_bind(registry, name, &wl_data_device_manager_interface, 3);
    else if (!strcmp(interface, zwp_primary_selection_device_manager_v1_interface.name))
        primaries = wl_registry_bind(registry, name, &zwp_primary_selection_device_manager_v1_interface, 1);
}

static void global_remove(void *data, struct wl_registry *registry, uint32_t name) {}
static const struct wl_registry_listener registry_listener = {global, global_remove};

static void copy_target(void *data, struct wl_data_source *source, const char *mime) {}
static void copy_send(void *data, struct wl_data_source *source, const char *mime, int32_t fd) {}
static void copy_cancelled(void *data, struct wl_data_source *source) { *(bool *)data = true; }
static const struct wl_data_source_listener copy_listener = {.target = copy_target, .send = copy_send, .cancelled = copy_cancelled};

static void primary_send(void *data, struct zwp_primary_selection_source_v1 *source, const char *mime, int32_t fd) {}
static void primary_cancelled(void *data, struct zwp_primary_selection_source_v1 *source) { *(bool *)data = true; }
static const struct zwp_primary_selection_source_v1_listener primary_listener = {primary_send, primary_cancelled};

static void *offer(bool primary, bool *cancelled)
{
    if (primary) {
        struct zwp_primary_selection_source_v1 *source = zwp_primary_selection_device_manager_v1_create_source(primaries);
        zwp_primary_selection_source_v1_add_listener(source, &primary_listener, cancelled);
        zwp_primary_selection_source_v1_offer(source, "text/plain");
        return source;
    }
    struct wl_data_source *source = wl_data_device_manager_create_data_source(copies);
    wl_data_source_add_listener(source, &copy_listener, cancelled);
    wl_data_source_offer(source, "text/plain");
    return source;
}

static void copy(bool primary, void *source, uint32_t serial)
{
    if (primary)
        zwp_primary_selection_device_v1_set_selection(primary_device, source, serial);
    else
        wl_data_device_set_selection(copy_device, source, serial);
    pump();
}

static void foreign_send(struct wlr_data_source *source, const char *mime, int32_t fd) {}
static const struct wlr_data_source_impl foreign_copy = {.send = foreign_send};
static void foreign_primary_send(struct wlr_primary_selection_source *source, const char *mime, int fd) {}
static const struct wlr_primary_selection_source_impl foreign_primary = {.send = foreign_primary_send};

static void copy_elsewhere(bool primary)
{
    if (primary) {
        struct wlr_primary_selection_source *source = calloc(1, sizeof(*source));
        wlr_primary_selection_source_init(source, &foreign_primary);
        wlr_seat_set_primary_selection(seat, source, wl_display_next_serial(server));
    } else {
        struct wlr_data_source *source = calloc(1, sizeof(*source));
        wlr_data_source_init(source, &foreign_copy);
        wlr_seat_set_selection(seat, source, wl_display_next_serial(server));
    }
    pump();
}

static void *owner(bool primary)
{
    return primary ? (void *)seat->primary_selection_source : (void *)seat->selection_source;
}

static int check(bool primary, struct wlr_seat_client *seat_client)
{
    static bool accepted, late, unknown, again;
    accepted = late = unknown = again = false;

    copy(primary, offer(primary, &accepted), wlr_seat_client_next_serial(seat_client));
    bool taken = owner(primary) && !accepted;
    uint32_t old = wlr_seat_client_next_serial(seat_client);
    copy_elsewhere(primary);
    void *elsewhere = owner(primary);
    bool replaced = accepted;

    copy(primary, offer(primary, &late), old);
    copy(primary, offer(primary, &unknown), wl_display_next_serial(server));
    bool kept = owner(primary) == elsewhere;

    void *source = offer(primary, &again);
    copy(primary, source, wlr_seat_client_next_serial(seat_client));
    void *current = owner(primary);
    copy(primary, source, old);
    bool stays = current != elsewhere && owner(primary) == current && !again;

    printf("[refused-copy-check] kind=%s taken=%d replaced=%d late_cancelled=%d unknown_cancelled=%d kept=%d repeat_stays=%d\n",
        primary ? "primary" : "clipboard", taken, replaced, late, unknown, kept, stays);
    return !(taken && replaced && late && unknown && kept && stays);
}

int main(void)
{
    int ends[2];
    server = wl_display_create();
    if (!server || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends))
        return 2;
    seat = wlr_seat_create(server, "seat0");
    wlr_data_device_manager_create(server);
    wlr_primary_selection_v1_device_manager_create(server);
    struct wl_listener on_copy = {.notify = set_copy}, on_primary = {.notify = set_primary};
    wl_signal_add(&seat->events.request_set_selection, &on_copy);
    wl_signal_add(&seat->events.request_set_primary_selection, &on_primary);

    struct wl_client *peer = wl_client_create(server, ends[0]);
    client = wl_display_connect_to_fd(ends[1]);
    wl_registry_add_listener(wl_display_get_registry(client), &registry_listener, NULL);
    pump();
    if (!client_seat || !copies || !primaries)
        return 2;
    copy_device = wl_data_device_manager_get_data_device(copies, client_seat);
    primary_device = zwp_primary_selection_device_manager_v1_get_device(primaries, client_seat);
    pump();

    struct wlr_seat_client *seat_client = wlr_seat_client_for_wl_client(seat, peer);
    int failed = check(false, seat_client) | check(true, seat_client);
    printf("[refused-copy-check] result=%s\n", failed ? "fail" : "pass");
    return failed;
}
