#include "board.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

/* Host utility for a single local flattened tree. */
static int parse_number(const char *s, uint64_t *value) {
  char *end;
  if (*s < '0' || *s > '9')
    return 0;
  errno = 0;
  uintmax_t number = strtoumax(s, &end, 0);
  if (errno || *end || number > UINT64_MAX)
    return 0;
  *value = (uint64_t)number;
  return 1;
}

int main(int argc, char **argv) {
  uint64_t start, size;
  if (argc != 4 || !parse_number(argv[2], &start) ||
      !parse_number(argv[3], &size)) {
    fprintf(stderr, "usage: r1-check-span TREE.dtb START BYTES\n");
    return 2;
  }
  FILE *f = fopen(argv[1], "rb");
  if (!f) {
    perror(argv[1]);
    return 2;
  }
  int result = 2;
  if (fseek(f, 0, SEEK_END) == 0) {
    long length = ftell(f);
    if (length > 0 && length <= (16L << 20) && fseek(f, 0, SEEK_SET) == 0) {
      void *data = malloc((size_t)length);
      if (data && fread(data, 1, (size_t)length, f) == (size_t)length) {
        enum r1_span_result status =
            r1_check_span(data, (size_t)length, start, size);
        static const char *const labels[] = {
            "clear-relative-to-tree", "outside-bank", "fixed-reservation",
            "unplaced-reservation", "invalid-or-unsupported"};
        puts(labels[status]);
        result = status == R1_DT_CLEAR ? 0 : 1;
      }
      free(data);
    }
  }
  fclose(f);
  if (result == 2)
    fprintf(stderr, "expected a readable DTB of at most 16 MiB\n");
  return result;
}
