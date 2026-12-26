/* A stand-in for librnqnx-embed built for a different ABI. The loader must
 * refuse it after reading the version; create and destroy abort so a loader
 * that calls past the check fails the test loudly. */
#include "react-native-qnx/embed/rnqnx_embed.h"

#include <stdlib.h>

uint32_t rnqnx_embed_abi_version(void) {
  return RNQNX_EMBED_ABI_VERSION + 1u;
}

rnqnx_embed_root* rnqnx_embed_create(void* parent_item, const char* bundle_path,
                                     const char* component, const char* initial_props_json,
                                     char* err_buf, size_t err_len) {
  (void)parent_item;
  (void)bundle_path;
  (void)component;
  (void)initial_props_json;
  (void)err_buf;
  (void)err_len;
  abort();
}

void rnqnx_embed_destroy(rnqnx_embed_root* root) {
  (void)root;
  abort();
}
