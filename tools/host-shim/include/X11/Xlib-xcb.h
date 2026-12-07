/* Minimal Xlib-xcb stand-in for headless codegen builds. */
#ifndef _XLIB_XCB_H_
#define _XLIB_XCB_H_
#include <X11/Xlib.h>
#include <xcb/xcb.h>
#ifdef __cplusplus
extern "C" {
#endif
xcb_connection_t *XGetXCBConnection(Display *display);
#ifdef __cplusplus
}
#endif
#endif
