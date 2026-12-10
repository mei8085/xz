// Quick check of counters: full decode then memlimit_set lower.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <lzma.h>

int
main(void)
{
	srand(7);
	size_t n = 4u << 20;
	uint8_t *raw = malloc(2 * n);
	for (size_t i = 0; i < 2 * n; i++)
		raw[i] = (uint8_t)(rand() >> 16);

	lzma_options_lzma o1, o2;
	lzma_lzma_preset(&o1, LZMA_PRESET_DEFAULT);
	o1.dict_size = 1u << 16;
	lzma_lzma_preset(&o2, LZMA_PRESET_DEFAULT);
	o2.dict_size = 8u << 20;
	lzma_filter f1[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &o1 },
		{ .id = LZMA_VLI_UNKNOWN } };
	lzma_filter f2[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &o2 },
		{ .id = LZMA_VLI_UNKNOWN } };

	lzma_stream enc = LZMA_STREAM_INIT;
	lzma_stream_encoder(&enc, f1, LZMA_CHECK_CRC32);
	size_t cap = 2 * n + (1u << 16);
	uint8_t *buf = malloc(cap);
	enc.next_in = raw; enc.avail_in = n;
	enc.next_out = buf; enc.avail_out = cap;
	lzma_filters_update(&enc, f2);
	enc.next_in = raw + n; enc.avail_in = n;
	lzma_ret r;
	do { r = lzma_code(&enc, LZMA_FINISH); } while (r == LZMA_OK);
	size_t in_size = cap - enc.avail_out;
	lzma_end(&enc);

	lzma_stream s = LZMA_STREAM_INIT;
	lzma_mt mt = {
		.flags = 0, .threads = 4, .timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = UINT64_MAX,
	};
	lzma_stream_decoder_mt(&s, &mt);
	s.next_in = buf; s.avail_in = in_size;
	do {
		uint8_t out[1u << 16];
		s.next_out = out; s.avail_out = sizeof(out);
		r = lzma_code(&s, LZMA_FINISH);
	} while (r == LZMA_OK);
	printf("decode: %d memusage=%zu\n", r, (size_t)lzma_memusage(&s));

	for (uint64_t lim = 1u << 22; lim >= (1u << 16); lim >>= 1) {
		r = lzma_memlimit_set(&s, lim);
		printf("set(%10zu) -> %d  memusage=%zu\n",
				(size_t)lim, r, (size_t)lzma_memusage(&s));
		if (r != LZMA_OK)
			break;
	}
	lzma_end(&s);
	free(buf); free(raw);
	return 0;
}
