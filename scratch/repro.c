// Reproducer for the memory-limit contract bugs in the threaded decoder.
// Build: see build_repro.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <lzma.h>

// ---- counting allocator ----
static size_t g_cur = 0;
static size_t g_peak = 0;

static void *
counting_alloc(void *opaque, size_t nmemb, size_t size)
{
	(void)opaque;
	size_t total = nmemb * size + sizeof(size_t);
	void *p = malloc(total);
	if (!p)
		return NULL;
	*(size_t *)p = total;
	g_cur += total;
	if (g_cur > g_peak)
		g_peak = g_cur;
	return (uint8_t *)p + sizeof(size_t);
}

static void
counting_free(void *opaque, void *ptr)
{
	(void)opaque;
	if (!ptr)
		return;
	void *base = (uint8_t *)ptr - sizeof(size_t);
	g_cur -= *(size_t *)base;
	free(base);
}

static lzma_allocator counting = {
	.alloc = counting_alloc,
	.free = counting_free,
	.opaque = NULL,
};

static uint8_t *in_buf;
static size_t in_size;
static uint8_t out_buf[1 << 16];

// Decode until MEMLIMIT_ERROR / STREAM_END / other.
// Returns the final lzma_ret.
static lzma_ret
run(lzma_stream *strm)
{
	lzma_ret ret;
	strm->next_in = in_buf;
	strm->avail_in = in_size;
	do {
		strm->next_out = out_buf;
		strm->avail_out = sizeof(out_buf);
		ret = lzma_code(strm, LZMA_FINISH);
		if (ret != LZMA_OK && ret != LZMA_STREAM_END)
			break;
	} while (ret != LZMA_STREAM_END);
	return ret;
}

int
main(void)
{
	FILE *f = fopen("data32.xz", "rb");
	if (!f) { perror("fopen"); return 1; }
	fseek(f, 0, SEEK_END);
	in_size = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	in_buf = malloc(in_size);
	fread(in_buf, 1, in_size, f);
	fclose(f);

	// Find the decoder memory need of one block with a huge limit.
	lzma_stream probe = LZMA_STREAM_INIT;
	probe.allocator = &counting;
	lzma_mt mth = {
		.flags = 0,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = UINT64_MAX,
	};
	if (lzma_stream_decoder_mt(&probe, &mth) != LZMA_OK) {
		fprintf(stderr, "probe init failed\n");
		return 1;
	}
	(void)run(&probe);
	uint64_t needed_huge = lzma_memusage(&probe);
	printf("full decode: lzma_memusage()=%zu peak_alloc=%zu\n",
			(size_t)needed_huge, g_peak);
	lzma_end(&probe);
	printf("after end: g_cur=%zu (should be 0)\n", g_cur);

	// Bug 1: stop limit just above filter-chain need but below full need,
	// so threaded blocks start, then MEMLIMIT_ERROR on a later block.
	// First learn the filter chain memusage with a deliberately tiny
	// limit (fails on the first block before any big allocations).
	lzma_stream s = LZMA_STREAM_INIT;
	s.allocator = &counting;
	lzma_mt mt = {
		.flags = 0,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = 4096,
	};
	lzma_ret ret = lzma_stream_decoder_mt(&s, &mt);
	if (ret != LZMA_OK) { fprintf(stderr, "init fail\n"); return 1; }

	ret = run(&s);
	printf("\nrun with stop=4096 -> ret=%d (expect 11=MEMLIMIT)\n", ret);
	uint64_t reported = lzma_memusage(&s);
	uint64_t limit = lzma_memlimit_get(&s);
	printf("at error: lzma_memusage()=%zu memlimit=%zu g_cur=%zu\n",
			(size_t)reported, (size_t)limit, g_cur);

	// Set the limit to exactly the reported memory usage.
	ret = lzma_memlimit_set(&s, reported);
	printf("memlimit_set(%zu) -> ret=%d\n", (size_t)reported, ret);
	ret = run(&s);
	printf("retry with limit=reported -> ret=%d (expect 0=STREAM_END)\n", ret);
	if (ret == LZMA_MEMLIMIT_ERROR) {
		printf("  BUG1 CONFIRMED: still MEMLIMIT_ERROR; "
				"now lzma_memusage()=%zu g_cur=%zu\n",
				(size_t)lzma_memusage(&s), g_cur);
	}
	lzma_end(&s);
	printf("after end: g_cur=%zu (should be 0)\n", g_cur);

	// Bug 2: reinitialize the SAME stream object with a low limit.
	// Caches from the previous life must not survive.
	lzma_stream s2 = LZMA_STREAM_INIT;
	s2.allocator = &counting;
	mt.memlimit_threading = UINT64_MAX;
	mt.memlimit_stop = UINT64_MAX;
	ret = lzma_stream_decoder_mt(&s2, &mt);
	ret = run(&s2);
	size_t before_reinit = g_cur;
	printf("\nfull decode done: ret=%d g_cur=%zu\n", ret, g_cur);

	mt.memlimit_threading = 4096;
	mt.memlimit_stop = 4096;
	ret = lzma_stream_decoder_mt(&s2, &mt);
	printf("reinit with stop=4096 -> ret=%d\n", ret);
	printf("after reinit: g_cur=%zu (before reinit it was %zu)\n",
			g_cur, before_reinit);
	if (g_cur > 1 << 20)
		printf("  BUG2 CONFIRMED: >1 MiB of caches survived reinit "
				"under a 4096-byte limit\n");

	printf("memlimit_get after reinit=%zu (limit query)\n",
			(size_t)lzma_memlimit_get(&s2));
	printf("memusage after reinit=%zu (actual accounting)\n",
			(size_t)lzma_memusage(&s2));
	lzma_end(&s2);
	printf("after end: g_cur=%zu (should be 0)\n", g_cur);

	return 0;
}
