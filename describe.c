#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ERR(...) return (fprintf(stderr, __VA_ARGS__), fprintf(stderr, "\n"), 1)
#define CHK(X, ...) if (!(X)) ERR(__VA_ARGS__)
#define CHK0(X) if (X) return 1

static inline unsigned flip32(unsigned i) {
  return
    (i &       0xFFu) << 24 |
    (i &     0xFF00u) <<  8 |
    (i &   0xFF0000u) >>  8 |
    (i & 0xFF000000u) >> 24;
}
static inline unsigned flip64(uint64_t i) {
  return
    (i &               0xFFull) << 56 |
    (i &             0xFF00ull) << 40 |
    (i &           0xFF0000ull) << 24 |
    (i &         0xFF000000ull) <<  8 |
    (i &       0xFF00000000ull) >>  8 |
    (i &     0xFF0000000000ull) >> 24 |
    (i &   0xFF000000000000ull) >> 40 |
    (i & 0xFF00000000000000ull) >> 56;
}

static int tell(FILE * f, long * res) {
  *res = ftell(f);
  CHK(*res >= 0, "Error checking file position");
  return 0;
}

static int tell_until_eof(FILE * f, long * res) {
  long tmp;
  CHK0(tell(f, &tmp));
  CHK(0 == fseek(f, 0, SEEK_END), "Error seeking to eof");
  CHK0(tell(f, res));
  CHK(0 == fseek(f, tmp, SEEK_SET), "Error rewinding");
  return 0;
}

int main(int argc, char ** argv) {
  CHK(argc == 2, "Usage: %s <file.mov>", argv[0]);

  FILE * f = fopen(argv[1], "rb");
  CHK(f, "Invalid file: %s", argv[1]);

  long fsz = 0;
  CHK0(tell_until_eof(f, &fsz));
  printf("file size: %ld\n", fsz);

  while (1) {
    unsigned sz4;
    CHK(fread(&sz4, 4, 1, f), "Error reading atom size");
    char id[5] = {0};
    CHK(fread(id, 4, 1, f), "Error reading atom type");

    uint64_t sz;
    if (sz4 == 0) {
      long eof;
      CHK0(tell_until_eof(f, &eof));
      sz = eof + 8;
    } else if (sz4 == 1) {
      CHK(fread(&sz, 8, 1, f), "Error reading extended size");
      sz = flip64(sz);
    } else {
      sz = flip32(sz4);
    }

    printf("%s %lld\n", id, sz);
    if (0 == strcmp(id, "moov")) {
      CHK(0 == fseek(f, sz - 8, SEEK_CUR), "Error skipping atom");
    } else {
      CHK(0 == fseek(f, sz - 8, SEEK_CUR), "Error skipping atom");
    }

    long tmp = ftell(f);
    CHK(tmp > 0, "Error checking file position");
    if (tmp >= fsz) break;
  }

  fclose(f);
}
