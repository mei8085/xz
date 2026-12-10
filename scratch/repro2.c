// Reproducer for the memory-limit contract bugs in the threaded decoder.
// Scenarios:
//   1. MEMLIMIT_ERROR with caches live (2nd block needs bigger dict):
//      lzma_memusage() must report enough that setting the limit to the
//      reported value allows decoding to continue to LZMA_STREAM_END.
//   2. Reinit of the same object with a low limit must free all caches.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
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

// Encode two blocks with different dictionary sizes into one .xz Stream.
static uint8_t *
make_two_block_file(size_t *out_size)
{
	// 4 MiB of random-ish data per block.
	size_t n = 4u << 20;
	uint8_t *raw = malloc(2 * n);
	for (size_t i = 0; i < 2 * n; i++)
		raw[i] = (uint8_t)(rand() >> 16);

	lzma_options_lzma opt_small, opt_big;
	lzma_lzma_preset(&opt_small, LZMA_PRESET_DEFAULT);
	opt_small.dict_size = 1u << 16;          // 64 KiB dictionary
	lzma_lzma_preset(&opt_big, LZMA_PRESET_DEFAULT);
	opt_big.dict_size = 8u << 20;            // 8 MiB dictionary

	lzma_filter f_small[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &opt_small },
		{ .id = LZMA_VLI_UNKNOWN }
	};
	lzma_filter f_big[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &opt_big },
		{ .id = LZMA_VLI_UNKNOWN }
	};

	lzma_stream enc = LZMA_STREAM_INIT;
	enc.allocator = &counting;
	lzma_ret ret = lzma_stream_encoder(&enc, f_small, LZMA_CHECK_CRC32);
	if (ret != LZMA_OK) { fprintf(stderr, "enc init %d\n", ret); exit(1); }

	size_t cap = 2 * n + (1u << 16);
	uint8_t *buf = malloc(cap);
	size_t pos = 0;
	enc.next_in = raw;
	enc.avail_in = n;
	enc.next_out = buf;
	enc.avail_out = cap;
	// Barrier ends block 1 and switches the filter chain for block 2.
	ret = lzma_filters_update(&enc, f_big);
	if (ret != LZMA_OK) { fprintf(stderr, "update %d\n", ret); exit(1); }

	enc.next_in = raw + n;
	enc.avail_in = n;
	do {
		ret = lzma_code(&enc, LZMA_FINISH);
	} while (ret == LZMA_OK);
	if (ret != LZMA_STREAM_END) {
		fprintf(stderr, "enc finish %d\n", ret);
		exit(1);
	}
	pos = cap - enc.avail_out;
	lzma_end(&enc);
	free(raw);
	*out_size = pos;
	return buf;
}

// Continues a stream that has already been fed input (do not reset next_in:
// after LZMA_FINISH the sequence state forbids changing the input amount).
// On MEMLIMIT_ERROR raises the limit to the reported memusage and retries.
// Returns 0 on STREAM_END, 1 if MEMLIMIT persists at the reported limit.
static int
continue_with_retry(lzma_stream *strm)
{
	lzma_ret ret;
	unsigned retries = 0;
	while (true) {
		uint8_t out[1u << 16];
		strm->next_out = out;
		strm->avail_out = sizeof(out);
		ret = lzma_code(strm, LZMA_FINISH);
		if (ret == LZMA_STREAM_END)
			return 0;
		if (ret == LZMA_OK)
			continue;
		if (ret != LZMA_MEMLIMIT_ERROR) {
			printf("  unexpected ret=%d\n", ret);
			return 2;
		}
		if (++retries > 4)
			return 1;
		uint64_t reported = lzma_memusage(strm);
		ret = lzma_memlimit_set(strm, reported);
		if (ret != LZMA_OK) {
			printf("  memlimit_set(%zu) rejected: %d\n",
					(size_t)reported, ret);
			return 1;
		}
		printf("  raised limit to reported %zu, retrying\n",
				(size_t)reported);
	}
}

// Drives until the first non-OK return; leaves the stream state untouched.
static lzma_ret
pump(lzma_stream *strm, const uint8_t *in, size_t in_size)
{
	strm->next_in = in;
	strm->avail_in = in_size;
	lzma_ret ret;
	do {
		uint8_t out[1u << 16];
		strm->next_out = out;
		strm->avail_out = sizeof(out);
		ret = lzma_code(strm, LZMA_FINISH);
	} while (ret == LZMA_OK);
	return ret;
}

int
main(void)
{
	srand(1234);
	size_t in_size;
	uint8_t *in = make_two_block_file(&in_size);
	printf("encoded %zu-byte two-block stream\n", in_size);

	// First learn the filter-chain memusage of block 2 with a stop limit
	// that is enough for block 1 but too small for block 2. The reported
	// memusage at MEMLIMIT_ERROR must already be the full requirement.
	lzma_stream probe = LZMA_STREAM_INIT;
	probe.allocator = &counting;
	lzma_mt mt = {
		.flags = 0,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = 1 << 20,          // 1 MiB: block 1 fits
	};
	lzma_stream_decoder_mt(&probe, &mt);
	lzma_ret r = pump(&probe, in, in_size);
	uint64_t block2_need = lzma_memusage(&probe);
	printf("\nblock2 probe (stop=1MiB): ret=%d reported_need=%zu\n",
			r, (size_t)block2_need);
	if (r != LZMA_MEMLIMIT_ERROR || block2_need < (8u << 20)) {
		printf("  probe sanity failed\n");
		return 3;
	}
	lzma_end(&probe);

	// Scenario 1: limit enough for block 1, too small for block 2.
	lzma_stream s = LZMA_STREAM_INIT;
	s.allocator = &counting;
	mt.memlimit_stop = 1 << 20;
	lzma_stream_decoder_mt(&s, &mt);

	r = pump(&s, in, in_size);
	uint64_t reported = lzma_memusage(&s);
	uint64_t cur_limit = lzma_memlimit_get(&s);
	printf("\nscenario1: pump -> ret=%d (expect 6=MEMLIMIT)\n", r);
	printf("  at error: lzma_memusage()=%zu limit=%zu actual_allocated=%zu\n",
			(size_t)reported, (size_t)cur_limit, g_cur);
	if (r != LZMA_MEMLIMIT_ERROR) {
		printf("  expected MEMLIMIT_ERROR, got %d\n", r);
		return 3;
	}

	// Contract: setting the limit to exactly the reported value and
	// continuing must reach STREAM_END.
	r = lzma_memlimit_set(&s, reported);
	printf("  memlimit_set(%zu) -> %d\n", (size_t)reported, r);
	int retry_rc = continue_with_retry(&s);
	int bug1 = (retry_rc != 0);
	printf("  continue at reported limit -> %s\n",
			bug1 ? "FAILED" : "STREAM_END");
	lzma_end(&s);
	printf("  after end: allocated=%zu\n", g_cur);

	// Scenario 2: reinit with a low limit must free all caches.
	lzma_stream s2 = LZMA_STREAM_INIT;
	s2.allocator = &counting;
	mt.memlimit_stop = UINT64_MAX;
	lzma_stream_decoder_mt(&s2, &mt);
	r = pump(&s2, in, in_size);
	size_t before = g_cur;
	printf("\nscenario2: full decode ret=%d, caches after decode=%zu\n",
			r, before);

	mt.memlimit_threading = 1;
	mt.memlimit_stop = 1 << 20;
	lzma_stream_decoder_mt(&s2, &mt);
	printf("  reinit stop=1MiB: actual_allocated=%zu reported_memusage=%zu\n",
			g_cur, (size_t)lzma_memusage(&s2));
	// Only the small base allocations of a freshly initialized decoder
	// may remain; nothing from the previous life's multi-megabyte caches.
	int bug2 = (g_cur > (1u << 18) || lzma_memusage(&s2) > (1u << 20));
	if (bug2)
		printf("  BUG2 CONFIRMED: caches invisible to the low limit\n");

	// And reinit'd decoder must still obey the limit on block 2.
	r = pump(&s2, in, in_size);
	printf("  pump after reinit -> ret=%d (expect 6=MEMLIMIT)\n", r);
	if (r != LZMA_MEMLIMIT_ERROR)
		bug2 = 1;
	lzma_end(&s2);
	printf("  after end: allocated=%zu\n", g_cur);

	// Scenario 3: lowering the limit at runtime must shrink caches and
	// the subsequent accounting must match the new limit. Use a stream of
	// uniform small blocks so decoding stays threaded and the worker
	// decoders remain cached (and freeable) at the end.
	size_t small_n = 4u << 20;
	uint8_t *small_raw = malloc(2 * small_n);
	for (size_t i = 0; i < 2 * small_n; i++)
		small_raw[i] = (uint8_t)(rand() >> 16);
	lzma_options_lzma opt_s;
	lzma_lzma_preset(&opt_s, LZMA_PRESET_DEFAULT);
	opt_s.dict_size = 1u << 16;
	lzma_filter fs[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &opt_s },
		{ .id = LZMA_VLI_UNKNOWN }
	};
	lzma_stream enc3 = LZMA_STREAM_INIT;
	enc3.allocator = &counting;
	lzma_stream_encoder(&enc3, fs, LZMA_CHECK_CRC32);
	size_t cap3 = 2 * small_n + (1u << 16);
	uint8_t *buf3 = malloc(cap3);
	enc3.next_in = small_raw;
	enc3.avail_in = 2 * small_n;
	enc3.next_out = buf3;
	enc3.avail_out = cap3;
	lzma_ret rr;
	do {
		rr = lzma_code(&enc3, LZMA_FINISH);
	} while (rr == LZMA_OK);
	size_t size3 = cap3 - enc3.avail_out;
	lzma_end(&enc3);
	free(small_raw);

	lzma_stream s3 = LZMA_STREAM_INIT;
	s3.allocator = &counting;
	mt.memlimit_threading = UINT64_MAX;
	mt.memlimit_stop = UINT64_MAX;
	lzma_stream_decoder_mt(&s3, &mt);
	rr = pump(&s3, buf3, size3);
	size_t caches_full = g_cur;
	printf("\nscenario3: threaded decode ret=%d, caches=%zu\n", rr, caches_full);

	const uint64_t low = 1u << 19; // 512 KiB
	rr = lzma_memlimit_set(&s3, low);
	printf("  lower limit to %zu -> ret=%d (expect 0)\n", (size_t)low, rr);
	printf("  after lowering: actual_allocated=%zu memusage=%zu\n",
			g_cur, (size_t)lzma_memusage(&s3));
	int bug3 = (rr != LZMA_OK || g_cur > low
			|| lzma_memusage(&s3) > low + (1u << 16));
	if (bug3)
		printf("  BUG3 CONFIRMED: lowering the limit did not free "
				"enough cached memory\n");

	// Raising it again must let another (identical) stream decode fully.
	rr = lzma_memlimit_set(&s3, UINT64_MAX);
	printf("  raise limit again -> ret=%d\n", rr);
	lzma_end(&s3);
	printf("  after end: allocated=%zu\n", g_cur);
	free(buf3);

	printf("\nRESULT: bug1=%d bug2=%d bug3=%d\n", bug1, bug2, bug3);
	free(in);
	return bug1 || bug2 || bug3;
}
