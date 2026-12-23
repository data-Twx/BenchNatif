#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: %s file r|w seconds\n", argv[0]); return 1; }
    const char *path = argv[1];
    int wr = argv[2][0] == 'w';
    double secs = atof(argv[3]);

    const off_t SIZE = 1LL << 30; /* 1 GiB */
    const size_t BS = 4096;
    void *buf;
    if (posix_memalign(&buf, BS, BS)) return 1;
    memset(buf, 1, BS);

    int fd = open(path, O_RDWR | O_DIRECT | (wr ? 0 : 0));
    if (fd < 0) { perror("open"); return 1; }

    /* allocate file space so writes don't hit metadata/extent allocation randomness */
    if (wr) {
        if (fallocate(fd, 0, 0, SIZE)) { perror("fallocate"); return 1; }
    }

    uint64_t rng = 0x9e3779b97f4a7c15ULL;
    double t0 = now(), t1;
    long ops = 0, errors = 0;
    for (;;) {
        for (int i = 0; i < 64; i++) {
            rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
            off_t off = (off_t)((rng * 0x2545F4914F6CDD1DULL) % (SIZE / BS)) * BS;
            ssize_t n = wr ? pwrite(fd, buf, BS, off) : pread(fd, buf, BS, off);
            if (n != (ssize_t)BS) errors++;
            ops++;
        }
        t1 = now();
        if (t1 - t0 >= secs) break;
    }
    double dt = t1 - t0;
    printf("random_4k_%s: %.0f IOPS, %.1f MB/s, errors=%ld (%.2fs)\n",
           wr ? "write" : "read", ops / dt, ops / dt * 4.0 / 1024.0, errors, dt);
    close(fd);
    free(buf);
    return 0;
}
