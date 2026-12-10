// Benchmark: 4-thread decompression of a multi-block .xz file.
// Reports wall time and peak allocated bytes via a counting allocator.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <lzma.h>

static size_t g_cur = 0, g_peak = 0;

static void *
c_alloc(void *o, size_t n, size_t s)
{
	(void)o;
	size_t t = n * s + sizeof(size_t);
	void *p = malloc(t);
	if (!p) return NULL;
	*(size_t *)p = t;
	g_cur += t;
	if (g_cur > g_peak) g_peak = g_cur;
	return (uint8_t *)p + sizeof(size_t);
}

static void
c_free(void *o, void *p)
{
	(void)o;
	if (!p) return;
	void *b = (uint8_t *)p - sizeof(size_t);
	g_cur -= *(size_t *)b;
	free(b);
}

static lzma_allocator alloc = { .alloc = c_alloc, .free = c_free };

static double
now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int
main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "data32.xz";
	int iters = argc > 2 ? atoi(argv[2]) : 10;

	FILE *f = fopen(path, "rb");
	if (!f) { perror("fopen"); return 1; }
	fseek(f, 0, SEEK_END);
	size_t in_size = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *in = malloc(in_size);
	if (fread(in, 1, in_size, f) != in_size) { fprintf(stderr, "short read\n"); return 1; }
	fclose(f);

	uint8_t *out = malloc(64u << 20);
	double best = 1e9;
	size_t total_out = 0;
	size_t peak = 0;

	for (int it = 0; it < iters; it++) {
		// Reset the counters so peak reflects one decode only.
		g_cur = 0;
		g_peak = 0;

		lzma_stream strm = LZMA_STREAM_INIT;
		strm.allocator = &alloc;
		lzma_mt mt = {
			.flags = 0,
			.threads = 4,
			.timeout = 0,
			.memlimit_threading = UINT64_MAX,
			.memlimit_stop = UINT64_MAX,
		};
		lzma_ret r = lzma_stream_decoder_mt(&strm, &mt);
		if (r != LZMA_OK) { fprintf(stderr, "init %d\n", r); return 1; }

		strm.next_in = in;
		strm.avail_in = in_size;
		double t0 = now();
		size_t produced = 0;
		do {
			strm.next_out = out;
			strm.avail_out = 64u << 20;
			r = lzma_code(&strm, LZMA_FINISH);
			produced = (64u << 20) - strm.avail_out;
		} while (r == LZMA_OK);
		double t1 = now();
		if (r != LZMA_STREAM_END) {
			fprintf(stderr, "decode failed %d\n", r);
			return 1;
		}
		double dt = t1 - t0;
		if (dt < best) best = dt;
		total_out = produced;
		if (g_peak > peak) peak = g_peak;
		lzma_end(&strm);
	}

	printf("iters=%d best_time=%.4f s out=%zu peak_alloc=%zu\n",
			iters, best, total_out, peak);
	free(in); free(out);
	return 0;
}
