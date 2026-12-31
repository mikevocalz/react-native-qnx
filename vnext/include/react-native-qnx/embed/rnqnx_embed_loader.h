/*
 * Header-only loader for librnqnx-embed. A host that must not link the
 * library at build time (it lives on a store mounted after boot) includes
 * this header and calls rnqnx_embed_load() with the library's path.
 *
 * The loader resolves the three entry points and refuses a library whose
 * rnqnx_embed_abi_version() differs from the RNQNX_EMBED_ABI_VERSION this
 * header carries, so a mismatched store is rejected before rnqnx_embed_create
 * is ever called. POSIX only (dlopen).
 */
#ifndef RNQNX_EMBED_LOADER_H
#define RNQNX_EMBED_LOADER_H

#include "rnqnx_embed.h"
#include "rnqnx_embed_host.h"

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct rnqnx_embed_api {
  void* library;
  uint32_t (*abi_version)(void);
  rnqnx_embed_root* (*create)(void* parent_item, const char* bundle_path, const char* component,
                              const char* initial_props_json, char* err_buf, size_t err_len);
  void (*destroy)(rnqnx_embed_root* root);
  /* NULL in a library older than the function. */
  int (*hardware_back)(rnqnx_embed_root* root);
  /* The host services of rnqnx_embed_host.h. Each is NULL in a library older
   * than the function; a host then runs its apps without that service. */
  int (*set_host)(const rnqnx_embed_host* host);
  void (*host_event)(uint32_t kind, int64_t a, int64_t b);
  int (*input)(rnqnx_embed_root* root, uint32_t kind, int32_t value);
} rnqnx_embed_api;

static inline void rnqnx_embed_loader_error(char* err_buf, size_t err_len, const char* what,
                                            const char* detail) {
  if (err_buf != NULL && err_len > 0) {
    snprintf(err_buf, err_len, "%s%s%s", what, detail != NULL ? ": " : "",
             detail != NULL ? detail : "");
  }
}

/*
 * Opens the library at `path` and fills `api`. Returns 0 on success. On
 * failure returns -1, leaves `api` zeroed, closes the library if it was
 * opened, and writes a message to `err_buf`.
 */
static inline int rnqnx_embed_load(const char* path, rnqnx_embed_api* api, char* err_buf,
                                   size_t err_len) {
  memset(api, 0, sizeof(*api));
  int flags = RTLD_NOW | RTLD_LOCAL;
#ifdef RTLD_NODELETE
  /* Qt keeps pointers into a library that has run: metatypes it registered
   * and the image provider it gave the host's QML engine. Keep the code
   * mapped after dlclose so those stay valid. */
  flags |= RTLD_NODELETE;
#endif
  void* library = dlopen(path, flags);
  if (library == NULL) {
    rnqnx_embed_loader_error(err_buf, err_len, "dlopen failed", dlerror());
    return -1;
  }
  uint32_t (*abi_version)(void) = NULL;
  *(void**)(&abi_version) = dlsym(library, "rnqnx_embed_abi_version");
  if (abi_version == NULL) {
    rnqnx_embed_loader_error(err_buf, err_len, "no rnqnx_embed_abi_version", dlerror());
    dlclose(library);
    return -1;
  }
  const uint32_t found = abi_version();
  if (found != RNQNX_EMBED_ABI_VERSION) {
    char detail[64];
    snprintf(detail, sizeof(detail), "library has %u, host expects %u", (unsigned)found,
             (unsigned)RNQNX_EMBED_ABI_VERSION);
    rnqnx_embed_loader_error(err_buf, err_len, "ABI version mismatch", detail);
    dlclose(library);
    return -1;
  }
  rnqnx_embed_api resolved;
  resolved.library = library;
  resolved.abi_version = abi_version;
  *(void**)(&resolved.create) = dlsym(library, "rnqnx_embed_create");
  *(void**)(&resolved.destroy) = dlsym(library, "rnqnx_embed_destroy");
  if (resolved.create == NULL || resolved.destroy == NULL) {
    rnqnx_embed_loader_error(err_buf, err_len, "missing rnqnx_embed_create or rnqnx_embed_destroy",
                             NULL);
    dlclose(library);
    return -1;
  }
  *(void**)(&resolved.hardware_back) = dlsym(library, "rnqnx_embed_hardware_back");
  *(void**)(&resolved.set_host) = dlsym(library, "rnqnx_embed_set_host");
  *(void**)(&resolved.host_event) = dlsym(library, "rnqnx_embed_host_event");
  *(void**)(&resolved.input) = dlsym(library, "rnqnx_embed_input");
  *api = resolved;
  return 0;
}

/* Releases a library opened by rnqnx_embed_load. Destroy every root first.
 * Where RTLD_NODELETE exists the code stays mapped; a later load is cheap. */
static inline void rnqnx_embed_unload(rnqnx_embed_api* api) {
  if (api->library != NULL) dlclose(api->library);
  memset(api, 0, sizeof(*api));
}

#ifdef __cplusplus
}
#endif

#endif /* RNQNX_EMBED_LOADER_H */
