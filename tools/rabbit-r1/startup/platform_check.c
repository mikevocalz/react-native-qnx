/* Host-only fixture runner, never included in the startup image. */
#include "board.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
  if (argc != 3) return 2;
  FILE *file = fopen(argv[1], "rb");
  if (!file || fseek(file, 0, SEEK_END)) return 2;
  long bytes = ftell(file);
  if (bytes <= 0 || bytes > 2 * 1024 * 1024 || fseek(file, 0, SEEK_SET)) return 2;
  void *tree = malloc((size_t)bytes);
  if (!tree || fread(tree, 1, (size_t)bytes, file) != (size_t)bytes) return 2;
  fclose(file);
  int accepted = r1_check_platform(tree, (size_t)bytes, strtoull(argv[2], NULL, 0));
  free(tree);
  return !accepted;
}
