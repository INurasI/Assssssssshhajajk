/* Minimal xcb stand-in for headless codegen builds (sandbox/CI hosts
   without xcb dev packages). Types and prototypes match the real API
   where the SDK uses them; link against stub libs in tools/host-shim/lib. */
#ifndef XCB_H
#define XCB_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct xcb_connection_t xcb_connection_t;
typedef uint32_t xcb_window_t;
typedef uint32_t xcb_visualid_t;
typedef uint32_t xcb_pixmap_t;
typedef uint32_t xcb_colormap_t;
typedef uint32_t xcb_timestamp_t;
typedef struct xcb_generic_error_t {
    uint8_t response_type; uint8_t error_code; uint16_t sequence;
    uint32_t resource_id; uint16_t minor_code; uint8_t major_code;
    uint8_t pad0; uint32_t pad[5]; uint32_t full_sequence;
} xcb_generic_error_t;
typedef struct { unsigned int sequence; } xcb_void_cookie_t;
typedef struct { unsigned int sequence; } xcb_get_geometry_cookie_t;
typedef struct xcb_get_geometry_reply_t {
    uint8_t response_type; uint8_t depth; uint16_t sequence; uint32_t length;
    xcb_window_t root; int16_t x; int16_t y; uint16_t width; uint16_t height;
    uint16_t border_width; uint8_t pad0[2];
} xcb_get_geometry_reply_t;
xcb_get_geometry_cookie_t xcb_get_geometry(xcb_connection_t *c, xcb_window_t drawable);
xcb_get_geometry_reply_t *xcb_get_geometry_reply(xcb_connection_t *c,
    xcb_get_geometry_cookie_t cookie, xcb_generic_error_t **e);
#ifdef __cplusplus
}
#endif
#endif
