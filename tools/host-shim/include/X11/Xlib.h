/* Minimal Xlib stand-in for headless codegen builds. */
#ifndef _XLIB_H_
#define _XLIB_H_
#ifdef __cplusplus
extern "C" {
#endif
typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef XID Window;
typedef XID Drawable;
typedef XID Pixmap;
typedef XID Cursor;
typedef XID Colormap;
typedef XID GContext;
typedef XID KeySym;
typedef unsigned long VisualID;
typedef unsigned long Time;
typedef int Status;
typedef int Bool;
#ifdef __cplusplus
}
#endif
#endif
