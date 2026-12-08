/* Minimal wayland-client stand-in for headless codegen builds. */
#ifndef WAYLAND_CLIENT_H
#define WAYLAND_CLIENT_H
#ifdef __cplusplus
extern "C" {
#endif
struct wl_display;
struct wl_surface;
struct wl_registry;
struct wl_compositor;
struct wl_shm;
struct wl_seat;
struct wl_shell;
struct wl_shell_surface;
struct wl_output;
#ifdef __cplusplus
}
#endif
#endif
