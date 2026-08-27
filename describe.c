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

static int read_u32(FILE * f, uint32_t * i) {
  int res = fread(i, 4, 1, f);
  *i = flip32(*i);
  return res;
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

static int read_hdr(FILE * f, uint64_t * sz, char id[5]) {
  unsigned sz4;
  CHK(read_u32(f, &sz4), "Error reading atom size");
  CHK(fread(id, 4, 1, f), "Error reading atom type");

  if (sz4 == 0) {
    long eof;
    CHK0(tell_until_eof(f, &eof));
    *sz = eof + 8;
  } else if (sz4 == 1) {
    CHK(fread(sz, 8, 1, f), "Error reading extended size");
    *sz = flip64(*sz);
  } else {
    *sz = sz4;
  }

  return 0;
}

static int loop_atoms(FILE * f, int64_t asz, int (*atom)(FILE *, const char *, uint64_t)) {
  while (asz > 0) {
    long now;
    CHK0(tell(f, &now));

    uint64_t sz;
    char id[5] = {0};
    CHK0(read_hdr(f, &sz, id));

    CHK0(atom(f, id, sz));

    asz -= sz;
    CHK(0 == fseek(f, now + sz, SEEK_SET), "Error skipping atom");
  }
  return 0;
}

typedef struct elst_s {
  char version;
  char flags[3];
  uint32_t num_entries;
} elst_t;
static int edts(FILE * f, const char * id, uint64_t sz) {
  if (0 == strcmp(id, "elst")) {
    elst_t hdr;
    CHK(fread(&hdr, sizeof(elst_t), 1, f), "Error reading edit entry");
    int n = flip32(hdr.num_entries);
    CHK(n * 12 + 16 == sz, "Entries are misaligned");
    for (int i = 0; i < n; i++) {
      uint32_t dur; CHK(read_u32(f, &dur), "Error reading edit entry duration");
      uint32_t tim; CHK(read_u32(f, &tim), "Error reading edit entry media time");
      uint32_t rti; CHK(read_u32(f, &rti), "Error reading edit entry media rate");
      float rate = (float)rti / (float)0x10000;
      printf("      - %d %d %f\n", dur, tim, rate);
    }
  } else {
    printf("      %s %lld\n", id, sz);
  }
  return 0;
}

static int stbl(FILE * f, const char * id, uint64_t sz) {
  printf("          %s %lld\n", id, sz);
  return 0;
}

static int minf(FILE * f, const char * id, uint64_t sz) {
  printf("        %s %lld\n", id, sz);
  if (0 == strcmp(id, "stbl")) {
    CHK0(loop_atoms(f, sz - 8, stbl));
  }
  return 0;
}

typedef struct mdhd_s {
  char version;
  char flags[3];
  uint32_t ctime;
  uint32_t mtime;
  uint32_t time_scale;
} mdhd_t;
static int mdia(FILE * f, const char * id, uint64_t sz) {
  printf("      %s %lld\n", id, sz);
  if (0 == strcmp(id, "mdhd")) {
    mdhd_t hdr;
    CHK(fread(&hdr, sizeof(mdhd_t), 1, f), "Error reading track header");
    printf("        timescale %d\n", flip32(hdr.time_scale));
  } else if (0 == strcmp(id, "minf")) {
    CHK0(loop_atoms(f, sz - 8, minf));
  }
  return 0;
}

typedef struct tkhd_s {
  char version;
  char flags[3];
  uint32_t ctime;
  uint32_t mtime;
  uint32_t track_id;
} tkhd_t;
static int trak(FILE * f, const char * id, uint64_t sz) {
  printf("    %s %lld\n", id, sz);
  if (0 == strcmp(id, "tkhd")) {
    tkhd_t hdr;
    CHK(fread(&hdr, sizeof(tkhd_t), 1, f), "Error reading track header");
    printf("      track id = %d\n", flip32(hdr.track_id));
  } else if (0 == strcmp(id, "edts")) {
    CHK0(loop_atoms(f, sz - 8, edts));
  } else if (0 == strcmp(id, "mdia")) {
    CHK0(loop_atoms(f, sz - 8, mdia));
  }
  return 0;
}

static int moov(FILE * f, const char * id, uint64_t sz) {
  printf("  %s %lld\n", id, sz);
  if (0 == strcmp(id, "trak")) {
    CHK0(loop_atoms(f, sz - 8, trak));
  }
  return 0;
}
static int root(FILE * f, const char * id, uint64_t sz) {
  printf("%s %lld\n", id, sz);
  if (0 == strcmp(id, "moov")) {
    CHK0(loop_atoms(f, sz - 8, moov));
  }
  return 0;
}

int main(int argc, char ** argv) {
  CHK(argc == 2, "Usage: %s <file.mov>", argv[0]);

  FILE * f = fopen(argv[1], "rb");
  CHK(f, "Invalid file: %s", argv[1]);

  long fsz = 0;
  CHK0(tell_until_eof(f, &fsz));
  printf("total file size: %ld\n", fsz);

  CHK0(loop_atoms(f, fsz, root));

  fclose(f);
}
