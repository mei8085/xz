#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <lzma.h>

static size_t g_cur = 0, g_peak = 0, allocs = 0, frees = 0;

static void *
c_alloc(void *o, size_t n, size_t s)
{
	(void)o;
	size_t t = n * s + sizeof(size_t);
	void *p = malloc(t);
	if (!p) return NULL;
	*(size_t *)p = t;
	g_cur += t; allocs++;
	if (g_cur > g_peak) g_peak = g_cur;
	return (uint8_t *)p + sizeof(size_t);
}

static void
c_free(void *o, void *p)
{
	(void)o;
	if (!p) return;
	void *b = (uint8_t *)p - sizeof(size_t);
	g_cur -= *(size_t *)b; frees++;
	free(b);
}

static lzma_allocator alloc = { .alloc = c_alloc, .free = c_free };

int
main(int argc, char **argv)
{
	FILE *f = fopen(argv[1], "rb");
	fseek(f, 0, SEEK_END);
	size_t in_size = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *in = malloc(in_size);
	fread(in, 1, in_size, f);
	fclose(f);

	lzma_stream strm = LZMA_STREAM_INIT;
	strm.allocator = &alloc;
	lzma_mt mt = { .flags = 0, .threads = 4, .timeout = 0,
		.memlimit_threading = UINT64_MAX, .memlimit_stop = UINT64_MAX };
	lzma_ret r = lzma_stream_decoder_mt(&strm, &mt);
	printf("init=%d\n", r);
	strm.next_in = in; strm.avail_in = in_size;
	uint8_t *out = malloc(64u << 20);
	do {
		strm.next_out = out; strm.avail_out = 64u << 20;
		r = lzma_code(&strm, LZMA_FINISH);
	} while (r == LZMA_OK);
	printf("decode=%d allocs=%zu frees=%zu g_cur_before_end=%zu\n",
			r, allocs, frees, g_cur);
	lzma_end(&strm);
	printf("after end: allocs=%zu frees=%zu g_cur=%zu (leak)\n",
			allocs, frees, g_cur);
	return 0;
}
