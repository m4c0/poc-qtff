#include <stdint.h>
#include <stdio.h>

#define ERR(...) return (fprintf(stderr, __VA_ARGS__), fprintf(stderr, "\n"), 1)
#define CHK(X, ...) if (!(X)) ERR(__VA_ARGS__)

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

int main(int argc, char ** argv) {
  CHK(argc == 2, "Usage: %s <file.mov>", argv[0]);

  FILE * f = fopen(argv[1], "rb");
  CHK(f, "Invalid file: %s", argv[1]);

  while (!feof(f)) {
    unsigned sz4;
    CHK(fread(&sz4, 4, 1, f), "Error reading atom size");
    char id[4];
    CHK(fread(id, 4, 1, f), "Error reading atom type");

    uint64_t sz;
    if (sz4 == 0) {
      long tmp = ftell(f);
      CHK(tmp > 0, "Error checking file position");
      CHK(0 == fseek(f, 0, SEEK_END), "Error seeking to eof");
      long eof = ftell(f);
      CHK(eof > 0, "Error checking file position");
      sz = eof - tmp + 8;
      CHK(0 == fseek(f, tmp, SEEK_SET), "Error rewinding");
    } else if (sz4 == 1) {
      CHK(fread(&sz, 8, 1, f), "Error reading extended size");
      sz = flip64(sz);
    } else {
      sz = flip32(sz4);
    }

    printf("%.4s %lld\n", id, sz);
    CHK(0 == fseek(f, sz - 8, SEEK_CUR), "Error skipping atom");
  }

  fclose(f);
}
