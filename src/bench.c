#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <omp.h>

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static uint64_t mix_work(uint64_t n, uint64_t seed) {
    uint64_t h = seed;
    for (uint64_t i = 0; i < n; i++) {
        h ^= h >> 33;
        h *= 0xff51afd7ed558ccdULL;
        h ^= h >> 29;
    }
    return h;
}

#include <immintrin.h>
__attribute__((noinline)) static double fma_work(long n, double a, double b) {
    __m256d A = _mm256_set1_pd(a), B = _mm256_set1_pd(b);
    __m256d x0 = _mm256_set1_pd(a + 1), x1 = _mm256_set1_pd(a + 2);
    __m256d x2 = _mm256_set1_pd(a + 3), x3 = _mm256_set1_pd(a + 4);
    __m256d x4 = _mm256_set1_pd(a + 5), x5 = _mm256_set1_pd(a + 6);
    __m256d x6 = _mm256_set1_pd(a + 7), x7 = _mm256_set1_pd(a + 8);
    for (long i = 0; i < n; i++) {
        x0 = _mm256_fmadd_pd(x0, B, A); x1 = _mm256_fmadd_pd(x1, B, A);
        x2 = _mm256_fmadd_pd(x2, B, A); x3 = _mm256_fmadd_pd(x3, B, A);
        x4 = _mm256_fmadd_pd(x4, B, A); x5 = _mm256_fmadd_pd(x5, B, A);
        x6 = _mm256_fmadd_pd(x6, B, A); x7 = _mm256_fmadd_pd(x7, B, A);
    }
    x0 = _mm256_add_pd(_mm256_add_pd(x0, x1), _mm256_add_pd(x2, x3));
    x1 = _mm256_add_pd(_mm256_add_pd(x4, x5), _mm256_add_pd(x6, x7));
    x0 = _mm256_add_pd(x0, x1);
    double out[4];
    _mm256_storeu_pd(out, x0);
    return out[0] + out[1] + out[2] + out[3];
}

static uint64_t sieve(long n) {
    unsigned char *v = calloc((size_t)n, 1);
    if (!v) return 0;
    for (long i = 2; i * i < n; i++)
        if (!v[i])
            for (long j = i * i; j < n; j += i) v[j] = 1;
    uint64_t c = 0;
    for (long i = 2; i < n; i++) c += !v[i];
    free(v);
    return c;
}

int main(void) {
    double t0, t1;
    uint64_t sink = 0;
    volatile double fsink;

    /* --- Integer hashing, single thread --- */
    const uint64_t N_MIX = 300000000ULL;
    t0 = now();
    sink ^= mix_work(N_MIX, 0x12345678ULL);
    t1 = now();
    printf("int_mix_1t:      %.2f Gops/s  (%.3fs)\n", N_MIX / (t1 - t0) / 1e9, t1 - t0);

    /* --- Integer hashing, all threads --- */
    int nt = omp_get_max_threads();
    t0 = now();
    #pragma omp parallel reduction(^:sink)
    {
        int id = omp_get_thread_num();
        sink ^= mix_work(N_MIX / 10, 0x9e3779b97f4a7c15ULL + id);
    }
    t1 = now();
    printf("int_mix_%dt:     %.2f Gops/s  (%.3fs)\n", nt,
           (N_MIX / 10) * nt / (t1 - t0) / 1e9, t1 - t0);

    /* --- DP FMA, single thread (8x AVX2 FMA per iteration = 64 FLOPs) --- */
    const long N_FMA = 200000000L;
    t0 = now();
    double r = fma_work(N_FMA, 1.0000001, 0.9999999);
    t1 = now();
    printf("fp64_fma_1t:     %.2f GFLOPS (%.3fs)\n", N_FMA * 64.0 / (t1 - t0) / 1e9, t1 - t0);
    fsink = r;

    /* --- DP FMA, all threads --- */
    t0 = now();
    double rsum = 0;
    #pragma omp parallel reduction(+:rsum)
    {
        int id = omp_get_thread_num();
        rsum += fma_work(N_FMA / 4, 1.0000001 + id * 1e-9, 0.9999999);
    }
    t1 = now();
    printf("fp64_fma_%dt:    %.2f GFLOPS (%.3fs)\n", nt,
           (N_FMA / 4) * 64.0 * nt / (t1 - t0) / 1e9, t1 - t0);
    fsink += rsum;

    /* --- Sieve of Eratosthenes, primes below 100M --- */
    t0 = now();
    uint64_t primes = sieve(100000000L);
    t1 = now();
    printf("sieve_100M:      %.3fs  (primes=%llu, checksum %llu)\n", t1 - t0,
           (unsigned long long)primes, (unsigned long long)(sink ^ 1));

    /* --- Memory bandwidth (STREAM-like), 256 MB arrays --- */
    size_t N = 32UL * 1024 * 1024; /* doubles */
    double *a = aligned_alloc(64, N * sizeof(double));
    double *b = aligned_alloc(64, N * sizeof(double));
    double *c = aligned_alloc(64, N * sizeof(double));
    if (!a || !b || !c) { printf("alloc fail\n"); return 1; }
    #pragma omp parallel for
    for (size_t i = 0; i < N; i++) { b[i] = 1.0; c[i] = 2.0; }

    double reps = 10;
    /* copy: a = b, single thread */
    t0 = now();
    for (int rr = 0; rr < reps; rr++) {
        for (size_t i = 0; i < N; i++) a[i] = b[i];
    }
    t1 = now();
    printf("mem_copy_1t:     %.2f GB/s  (%.3fs)\n",
           (reps * N * 8.0 * 2) / (t1 - t0) / 1e9, t1 - t0);

    /* copy: a = b, all threads */
    t0 = now();
    for (int rr = 0; rr < reps; rr++) {
        #pragma omp parallel for
        for (size_t i = 0; i < N; i++) a[i] = b[i];
    }
    t1 = now();
    printf("mem_copy_%dt:    %.2f GB/s  (%.3fs)\n", nt,
           (reps * N * 8.0 * 2) / (t1 - t0) / 1e9, t1 - t0);

    /* triad: a = b + s*c */
    double s = 3.0;
    double chk = 0;
    t0 = now();
    for (int rr = 0; rr < reps; rr++) {
        #pragma omp parallel for reduction(+:chk)
        for (size_t i = 0; i < N; i++) { a[i] = b[i] + s * c[i]; chk += a[i]; }
    }
    t1 = now();
    printf("mem_triad_%dt:   %.2f GB/s  (%.3fs)\n", nt,
           (reps * N * 8.0 * 3) / (t1 - t0) / 1e9, t1 - t0);
    fsink += chk;
    double sum = a[0] + a[N - 1];
    printf("checksum: %.1f %.1f %.1f\n", (double)(sink & 0xff), fsink, sum);
    free(a); free(b); free(c);
    return 0;
}
