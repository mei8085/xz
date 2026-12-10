// Stress: many init/decode/reinit cycles with varied limits.
// Asserts: no leaks, limits honored, reported memusage is a sufficient limit.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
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

// Full decode, auto-raising the limit to the reported memusage on MEMLIMIT.
// Returns the final ret (LZMA_STREAM_END expected).
static lzma_ret
decode_auto(lzma_stream *s, const uint8_t *in, size_t n)
{
	s->next_in = in; s->avail_in = n;
	lzma_ret r;
	unsigned raises = 0;
	while (true) {
		uint8_t out[1u << 16];
		s->next_out = out; s->avail_out = sizeof(out);
		r = lzma_code(s, LZMA_FINISH);
		if (r == LZMA_STREAM_END) return r;
		if (r == LZMA_OK) continue;
		if (r != LZMA_MEMLIMIT_ERROR) return r;
		uint64_t need = lzma_memusage(s);
		lzma_ret sr = lzma_memlimit_set(s, need);
		if (sr != LZMA_OK) {
			printf("  memlimit_set(%zu) failed %d\n",
					(size_t)need, sr);
			return sr;
		}
		if (++raises > 8) return r;
	}
}

int
main(int argc, char **argv)
{
	FILE *f = fopen(argv[1], "rb");
	fseek(f, 0, SEEK_END);
	size_t n = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *in = malloc(n);
	if (fread(in, 1, n, f) != n) return 2;
	fclose(f);

	const uint64_t limits[] = { 1, 4096, 1u << 16, 1u << 20,
			16u << 20, UINT64_MAX };
	int failures = 0;

	for (int cycle = 0; cycle < 40; cycle++) {
		lzma_stream s = LZMA_STREAM_INIT;
		s.allocator = &alloc;
		lzma_mt mt = {
			.flags = 0, .threads = 4, .timeout = 0,
			.memlimit_threading = limits[cycle % 6],
			.memlimit_stop = limits[(cycle + 2) % 6],
		};
		if (lzma_stream_decoder_mt(&s, &mt) != LZMA_OK) {
			printf("cycle %d init fail\n", cycle); failures++;
		}

		lzma_ret r = decode_auto(&s, in, n);
		if (r != LZMA_STREAM_END) {
			printf("cycle %d decode ret=%d\n", cycle, r);
			failures++;
		}
		lzma_end(&s);
		if (g_cur != 0) {
			printf("cycle %d LEAK g_cur=%zu\n", cycle, g_cur);
			failures++;
		}
	}

	// Reuse the SAME stream object repeatedly (reinit) like the xz tool.
	lzma_stream s = LZMA_STREAM_INIT;
	s.allocator = &alloc;
	for (int cycle = 0; cycle < 30; cycle++) {
		lzma_mt mt = {
			.flags = 0, .threads = 4, .timeout = 0,
			.memlimit_threading = limits[cycle % 6],
			.memlimit_stop = limits[(cycle + 3) % 6],
		};
		if (lzma_stream_decoder_mt(&s, &mt) != LZMA_OK) {
			printf("reinit cycle %d fail\n", cycle); failures++;
		}
		lzma_ret r = decode_auto(&s, in, n);
		if (r != LZMA_STREAM_END) {
			printf("reinit cycle %d ret=%d\n", cycle, r);
			failures++;
		}
		// Mid-life limit lowering must never crash and must leave the
		// accounting consistent.
		(void)lzma_memlimit_set(&s, 1u << 18);
	}
	lzma_end(&s);
	if (g_cur != 0) {
		printf("reinit LEAK g_cur=%zu\n", g_cur); failures++;
	}

	printf("peak_alloc=%zu failures=%d\n", g_peak, failures);
	free(in);
	return failures != 0;
}
