// Private test compositor. With no notifier the watcher must use Mutter.
#include "idle-server.h"
#include <stdio.h>
#include <unistd.h>

static struct wl_resource *notification;

static void subscribe(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                      uint32_t timeout, struct wl_resource *seat)
{
    (void)manager;
    (void)seat;
    notification = wl_resource_create(client, &ext_idle_notification_v1_interface, 1, id);
    printf("%u\n", timeout);
}

static void bind_global(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    static const struct ext_idle_notifier_v1_interface impl = {.get_idle_notification = subscribe};
    const struct wl_interface *interface = data;
    struct wl_resource *resource = wl_resource_create(client, interface, version, id);
    if (interface == &ext_idle_notifier_v1_interface)
        wl_resource_set_implementation(resource, &impl, NULL, NULL);
}

static int command(int fd, uint32_t mask, void *data)
{
    (void)mask;
    char c;
    if (read(fd, &c, 1) != 1)
        wl_display_terminate(data);
    else if (c == 'i')
        ext_idle_notification_v1_send_idled(notification);
    else if (c == 'r')
        ext_idle_notification_v1_send_resumed(notification);
    return 0;
}

int main(int argc, char **argv)
{
    (void)argv;
    struct wl_display *display = wl_display_create();
    if (!display || wl_display_add_socket(display, "test-display") < 0)
        return 1;
    wl_global_create(display, &wl_seat_interface, 1, (void *)&wl_seat_interface, bind_global);
    if (argc > 1)
        wl_global_create(display, &ext_idle_notifier_v1_interface, 1,
                         (void *)&ext_idle_notifier_v1_interface, bind_global);
    struct wl_event_source *input = wl_event_loop_add_fd(wl_display_get_event_loop(display),
                                                        STDIN_FILENO, WL_EVENT_READABLE,
                                                        command, display);
    setbuf(stdout, NULL);
    puts("ready");
    wl_display_run(display);
    wl_event_source_remove(input);
    wl_display_destroy_clients(display);
    wl_display_destroy(display);
    return 0;
}
