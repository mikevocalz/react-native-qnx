/*
 * C entry point of librnqnx-embed, for hosts that load the library at run
 * time with dlopen() instead of linking it.
 *
 * No C++ type crosses this boundary. The QQuickItem the app is mounted into
 * is passed as `void*`, and the root comes back as an opaque handle. The C++
 * API in ReactRoot.h is what these functions call.
 *
 * Before calling rnqnx_embed_create(), a host compares
 * rnqnx_embed_abi_version() with the RNQNX_EMBED_ABI_VERSION it was compiled
 * with and refuses the library if they differ. rnqnx_embed_loader.h does that.
 *
 * Every function runs on the Qt GUI thread.
 */
#ifndef RNQNX_EMBED_H
#define RNQNX_EMBED_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Raised whenever a signature or the meaning of an argument changes. A new
 * function does not raise it: hosts look newer functions up one by one. */
#define RNQNX_EMBED_ABI_VERSION 1u

#if defined(_WIN32)
#define RNQNX_EMBED_EXPORT __declspec(dllexport)
#else
#define RNQNX_EMBED_EXPORT __attribute__((visibility("default")))
#endif

/* A mounted React Native root. Opaque. */
typedef struct rnqnx_embed_root rnqnx_embed_root;

/* The RNQNX_EMBED_ABI_VERSION this library was built with. */
RNQNX_EMBED_EXPORT uint32_t rnqnx_embed_abi_version(void);

/*
 * Mounts `component` from the bundle at `bundle_path` into `parent_item`, a
 * QQuickItem* whose QML engine compiles React's view types (the item must
 * have been created by a QQmlEngine, or have one set with
 * QQmlEngine::setContextForObject). Pass the pointer converted to QQuickItem*
 * before the cast to void*, not a pointer to a subclass with other bases.
 * The root fills the item and follows its size. Load one copy of this
 * library per process: two copies would each install their own image
 * provider in a shared engine.
 *
 * `initial_props_json` is a JSON object for the root component's props, or
 * NULL or "" for none.
 *
 * Returns the root, or NULL. On NULL, `err_buf` (if not NULL) holds a
 * NUL-terminated message of at most `err_len - 1` bytes that starts with the
 * numeric failure code: "3: cannot read ...". Codes match
 * rnqnx::embed::MountErrorCode. 6 is a C-level argument error, such as a
 * NULL pointer or props that are not a JSON object; 7 is an internal error.
 *
 * Blocks until the bundle has run and the first render is committed.
 */
RNQNX_EMBED_EXPORT rnqnx_embed_root* rnqnx_embed_create(void* parent_item,
                                                        const char* bundle_path,
                                                        const char* component,
                                                        const char* initial_props_json,
                                                        char* err_buf, size_t err_len);

/* Unmounts the app and releases its Hermes runtime. NULL is ignored. Call it
 * on the GUI thread; a call from another thread logs a warning and does
 * nothing. */
RNQNX_EMBED_EXPORT void rnqnx_embed_destroy(rnqnx_embed_root* root);

/*
 * Added after the first ABI 1 release, so a host looks it up with dlsym() and
 * treats a library without it as one whose apps never handle Back.
 *
 * Sends the hardware Back press to the app. Returns 1 when a BackHandler
 * listener handled it (a navigator popped a screen), 0 when none did (the app
 * is at its root and the host should close it), and -1 for a NULL root or a
 * call off the GUI thread.
 */
RNQNX_EMBED_EXPORT int rnqnx_embed_hardware_back(rnqnx_embed_root* root);

#ifdef __cplusplus
}
#endif

#endif /* RNQNX_EMBED_H */
