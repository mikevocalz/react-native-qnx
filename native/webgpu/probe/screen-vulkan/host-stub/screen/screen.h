#pragma once
// Host-only declarations of the Screen calls the probe uses. They let
// main.cpp and its sources compile with -fsyntax-only on a machine without the
// QNX SDP. Nothing here links or runs. Signatures follow the QNX Screen docs:
// https://www.qnx.com/developers/docs/8.0/com.qnx.doc.screen/topic/screen_8h.html

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _screen_context *screen_context_t;
typedef struct _screen_window *screen_window_t;

enum { SCREEN_APPLICATION_CONTEXT = 0 };
enum { SCREEN_PROPERTY_SIZE = 40 };

int screen_create_context(screen_context_t *pctx, int flags);
int screen_destroy_context(screen_context_t ctx);
int screen_create_window(screen_window_t *pwin, screen_context_t ctx);
int screen_destroy_window(screen_window_t win);
int screen_get_window_property_iv(screen_window_t win, int pname, int *param);

#ifdef __cplusplus
}
#endif
