// SPDX-License-Identifier: 0BSD

///////////////////////////////////////////////////////////////////////////////
//
/// \file       test_memlimit.c
/// \brief      Tests memory usage limit in decoders
//
//  Author:     Lasse Collin
//
///////////////////////////////////////////////////////////////////////////////

#include "tests.h"
#include "mythread.h"


#define MEMLIMIT_TOO_LOW 1234U
#define MEMLIMIT_HIGH_ENOUGH (2U << 20)


static uint8_t *in;
static size_t in_size;

#ifdef HAVE_DECODERS
static uint8_t out[8192];
#endif

// Counting allocator: tracks the bytes currently outstanding so that tests
// can assert how much memory a decoder really holds, independently of the
// (estimate-based) value returned by lzma_memusage().
#ifdef HAVE_DECODERS
static size_t mem_current;
static size_t mem_peak;

static void *
counting_alloc(void *opaque, size_t nmemb, size_t size)
{
	(void)opaque;
	const size_t total = nmemb * size + sizeof(size_t);
	void *ptr = malloc(total);
	if (ptr == NULL)
		return NULL;

	*(size_t *)ptr = total;
	mem_current += total;
	if (mem_current > mem_peak)
		mem_peak = mem_current;
	return (uint8_t *)ptr + sizeof(size_t);
}

static void
counting_free(void *opaque, void *ptr)
{
	(void)opaque;
	if (ptr == NULL)
		return;

	void *base = (uint8_t *)ptr - sizeof(size_t);
	mem_current -= *(size_t *)base;
	free(base);
}

static const lzma_allocator counting_allocator = {
	.alloc = &counting_alloc,
	.free = &counting_free,
	.opaque = NULL,
};
#endif

// A file made of two concatenated .xz Streams whose LZMA2 dictionaries have
// different sizes. The decoder is initialized with LZMA_CONCATENATED so it
// keeps running on the same object across both Streams. This triggers
// LZMA_MEMLIMIT_ERROR on the second Stream while caches from the first one
// may still be held.
#if defined(MYTHREAD_ENABLED) && defined(HAVE_ENCODERS) && defined(HAVE_DECODERS)
static uint8_t *two_block_in;
static size_t two_block_in_size;

// Size of the first concatenated Stream, so a test can feed the two Streams
// to the decoder separately.
static size_t first_stream_size;

// Encode one .xz Stream of "size" bytes from raw using the given dictionary.
// The multithreaded encoder is used with block_size equal to the input size
// so that the resulting Block has known Compressed and Uncompressed Sizes.
// The decoder then keeps using threaded mode (instead of falling back to the
// single-threaded direct mode), which is needed to exercise cached workers.
static size_t
encode_one_stream(uint8_t *dest, size_t dest_cap, const uint8_t *raw,
		size_t size, uint32_t dict_size)
{
	lzma_options_lzma opt;
	lzma_lzma_preset(&opt, LZMA_PRESET_DEFAULT);
	opt.dict_size = dict_size;

	lzma_filter filters[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &opt },
		{ .id = LZMA_VLI_UNKNOWN },
	};

	lzma_mt mt = {
		.flags = 0,
		.threads = 1,
		.block_size = size,
		.timeout = 0,
		.preset = 0,
		.filters = filters,
		.check = LZMA_CHECK_CRC32,
	};

	lzma_stream enc = LZMA_STREAM_INIT;
	assert_lzma_ret(lzma_stream_encoder_mt(&enc, &mt), LZMA_OK);

	enc.next_in = raw;
	enc.avail_in = size;
	enc.next_out = dest;
	enc.avail_out = dest_cap;

	lzma_ret ret;
	do {
		ret = lzma_code(&enc, LZMA_FINISH);
	} while (ret == LZMA_OK);
	assert_lzma_ret(ret, LZMA_STREAM_END);

	const size_t encoded = dest_cap - enc.avail_out;
	lzma_end(&enc);
	return encoded;
}

static void
test_memlimit_setup_two_block_stream(void)
{
	// Two 64 KiB chunks of random data.
	const size_t chunk = 64u << 10;
	uint8_t *raw = tuktest_malloc(2 * chunk);
	for (size_t i = 0; i < 2 * chunk; ++i)
		raw[i] = (uint8_t)(rand() >> 16);

	static uint8_t compressed[512u << 10];

	// First Stream: small dictionary.
	size_t pos = encode_one_stream(compressed, sizeof(compressed),
			raw, chunk, 1u << 16);
	first_stream_size = pos;

	// Second Stream, appended right after the first: bigger dictionary.
	pos += encode_one_stream(compressed + pos, sizeof(compressed) - pos,
			raw + chunk, chunk, 1u << 20);

	two_block_in_size = pos;
	two_block_in = tuktest_malloc(two_block_in_size);
	memcpy(two_block_in, compressed, two_block_in_size);
}

// A single .xz Stream containing two Blocks with known sizes. The first Block
// ends at same_stream_block1_end (just after the Block Padding/Check). This
// lets a test decode Block 1, free the cached worker by lowering the limit,
// and then continue with Block 2 on the same Stream (without reinitializing
// the decoder), which is the scenario that requires worker threads to stay
// reusable after their cached Block decoder has been released.
static uint8_t *same_stream_in;
static size_t same_stream_in_size;
static size_t same_stream_block1_end;

static void
test_memlimit_setup_same_stream(void)
{
	const size_t chunk = 64u << 10;
	uint8_t *raw = tuktest_malloc(2 * chunk);
	for (size_t i = 0; i < 2 * chunk; ++i)
		raw[i] = (uint8_t)(rand() >> 16);

	lzma_options_lzma opt;
	lzma_lzma_preset(&opt, LZMA_PRESET_DEFAULT);
	opt.dict_size = 1u << 16;
	lzma_filter filters[2] = {
		{ .id = LZMA_FILTER_LZMA2, .options = &opt },
		{ .id = LZMA_VLI_UNKNOWN },
	};

	// One Stream, two equally sized Blocks (so both carry known sizes).
	lzma_mt mt = {
		.flags = 0,
		.threads = 1,
		.block_size = chunk,
		.timeout = 0,
		.preset = 0,
		.filters = filters,
		.check = LZMA_CHECK_CRC32,
	};

	static uint8_t compressed[512u << 10];
	lzma_stream enc = LZMA_STREAM_INIT;
	assert_lzma_ret(lzma_stream_encoder_mt(&enc, &mt), LZMA_OK);
	enc.next_in = raw;
	enc.avail_in = 2 * chunk;
	enc.next_out = compressed;
	enc.avail_out = sizeof(compressed);

	lzma_ret ret;
	do {
		ret = lzma_code(&enc, LZMA_FINISH);
	} while (ret == LZMA_OK);
	assert_lzma_ret(ret, LZMA_STREAM_END);
	same_stream_in_size = sizeof(compressed) - enc.avail_out;
	lzma_end(&enc);

	// Parse the Stream Footer to locate the Index field.
	lzma_stream_flags footer;
	assert_lzma_ret(lzma_stream_footer_decode(&footer,
			compressed + same_stream_in_size
				- LZMA_STREAM_HEADER_SIZE), LZMA_OK);

	const size_t index_pos = same_stream_in_size
			- LZMA_STREAM_HEADER_SIZE - footer.backward_size;

	// Read the first Block's on-disk size from the Index.
	lzma_index *index = NULL;
	size_t index_in_pos = index_pos;
	uint64_t index_memlimit = UINT64_MAX;
	assert_lzma_ret(lzma_index_buffer_decode(&index, &index_memlimit, NULL,
			compressed, &index_in_pos, same_stream_in_size),
			LZMA_OK);

	lzma_index_iter iter;
	lzma_index_iter_init(&iter, index);
	assert_false(lzma_index_iter_next(&iter, LZMA_INDEX_ITER_BLOCK));
	const uint64_t block1_disk = (iter.block.unpadded_size + 3)
			& ~(lzma_vli)3;
	lzma_index_end(index, NULL);

	// Stream Header (12 bytes) followed by the first Block.
	same_stream_block1_end = LZMA_STREAM_HEADER_SIZE
			+ (size_t)block1_disk;

	same_stream_in = tuktest_malloc(same_stream_in_size);
	memcpy(same_stream_in, compressed, same_stream_in_size);
}
#endif


static void
test_memlimit_stream_decoder(void)
{
#ifndef HAVE_DECODERS
	assert_skip("Decoder support disabled");
#else
	lzma_stream strm = LZMA_STREAM_INIT;
	assert_lzma_ret(lzma_stream_decoder(&strm, MEMLIMIT_TOO_LOW, 0),
			LZMA_OK);

	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	assert_uint_eq(lzma_memlimit_get(&strm), MEMLIMIT_TOO_LOW);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_TOO_LOW + 1),
			LZMA_MEMLIMIT_ERROR);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);

	// This fails before commit 660739f99ab211edec4071de98889fb32ed04e98
	// (liblzma <= 5.2.6, liblzma <= 5.3.3alpha). It was fixed in 5.2.7.
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);

	lzma_end(&strm);
#endif
}


static void
test_memlimit_stream_decoder_mt(void)
{
#ifndef MYTHREAD_ENABLED
	assert_skip("Threading support disabled");
#elif !defined(HAVE_DECODERS)
	assert_skip("Decoder support disabled");
#else
	lzma_stream strm = LZMA_STREAM_INIT;
	lzma_mt mt = {
		.flags = 0,
		.threads = 1,
		.timeout = 0,
		.memlimit_threading = 0,
		.memlimit_stop = MEMLIMIT_TOO_LOW,
	};

	assert_lzma_ret(lzma_stream_decoder_mt(&strm, &mt), LZMA_OK);

	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	assert_uint_eq(lzma_memlimit_get(&strm), MEMLIMIT_TOO_LOW);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_TOO_LOW + 1),
			LZMA_MEMLIMIT_ERROR);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);
	lzma_end(&strm);
#endif
}


static void
test_memlimit_alone_decoder(void)
{
#ifndef HAVE_DECODERS
	assert_skip("Decoder support disabled");
#else
	size_t alone_size;
	uint8_t *alone_buf = tuktest_file_from_srcdir(
			"files/good-unknown_size-with_eopm.lzma", &alone_size);

	lzma_stream strm = LZMA_STREAM_INIT;
	assert_lzma_ret(lzma_alone_decoder(&strm, MEMLIMIT_TOO_LOW), LZMA_OK);

	strm.next_in = alone_buf;
	strm.avail_in = alone_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	assert_uint_eq(lzma_memlimit_get(&strm), MEMLIMIT_TOO_LOW);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_TOO_LOW + 1),
			LZMA_MEMLIMIT_ERROR);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);
	lzma_end(&strm);
#endif
}


static void
test_memlimit_auto_decoder(void)
{
#ifndef HAVE_DECODERS
	assert_skip("Decoder support disabled");
#else
	lzma_stream strm = LZMA_STREAM_INIT;
	assert_lzma_ret(lzma_auto_decoder(&strm, MEMLIMIT_TOO_LOW, 0),
			LZMA_OK);

	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	assert_uint_eq(lzma_memlimit_get(&strm), MEMLIMIT_TOO_LOW);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_TOO_LOW + 1),
			LZMA_MEMLIMIT_ERROR);
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);

	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);
	lzma_end(&strm);
#endif
}


#if defined(MYTHREAD_ENABLED) && defined(HAVE_ENCODERS) && defined(HAVE_DECODERS)
// After LZMA_MEMLIMIT_ERROR the value reported by lzma_memusage() must be a
// sufficient limit: setting memlimit_stop to exactly that value and calling
// lzma_code() again must reach LZMA_STREAM_END. The second concatenated
// Stream needs more memory than the first one, so caches from the finished
// Stream are held when the error occurs.
static void
test_memlimit_stream_decoder_mt_continue(void)
{
	lzma_stream strm = LZMA_STREAM_INIT;
	lzma_mt mt = {
		.flags = LZMA_CONCATENATED,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		// Enough for the first Stream, too small for the second.
		.memlimit_stop = 1u << 18,
	};

	assert_lzma_ret(lzma_stream_decoder_mt(&strm, &mt), LZMA_OK);

	strm.next_in = two_block_in;
	strm.avail_in = two_block_in_size;

	// Drain output until the second Stream hits the memory limit.
	lzma_ret ret;
	do {
		strm.next_out = out;
		strm.avail_out = sizeof(out);
		ret = lzma_code(&strm, LZMA_FINISH);
	} while (ret == LZMA_OK);
	assert_lzma_ret(ret, LZMA_MEMLIMIT_ERROR);

	// The reported value must cover the Stream that could not be decoded.
	const uint64_t needed = lzma_memusage(&strm);
	assert_true(needed > mt.memlimit_stop);

	// Raising the limit to exactly the reported value must be accepted.
	assert_lzma_ret(lzma_memlimit_set(&strm, needed), LZMA_OK);
	assert_uint_eq(lzma_memlimit_get(&strm), needed);

	// And decoding must continue all the way to the end.
	do {
		strm.next_out = out;
		strm.avail_out = sizeof(out);
		ret = lzma_code(&strm, LZMA_FINISH);
	} while (ret == LZMA_OK);
	assert_lzma_ret(ret, LZMA_STREAM_END);
	lzma_end(&strm);
}

// Lowering the memory limit in the middle of decoding must free cached Block
// decoders without orphaning the worker thread that held it: the worker must
// stay reusable for the Block that follows. This uses a single Stream with
// two Blocks. Block 1 is decoded first, then the limit is lowered to release
// the cached worker decoder and raised again; Block 2 must then decode on the
// same decoder without any reinitialization. With a single worker thread,
// removing it from the free stack would leave no thread to run Block 2.
static void
test_memlimit_stream_decoder_mt_lower_and_continue(void)
{
	lzma_stream strm = LZMA_STREAM_INIT;
	lzma_mt mt = {
		.flags = 0,
		.threads = 1,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = MEMLIMIT_HIGH_ENOUGH,
	};
	assert_lzma_ret(lzma_stream_decoder_mt(&strm, &mt), LZMA_OK);

	// Decode Block 1 completely. Keep calling lzma_code() until
	// LZMA_BUF_ERROR to guarantee the worker went idle and its Block
	// decoder is cached rather than still active.
	strm.next_in = same_stream_in;
	strm.avail_in = same_stream_block1_end;
	lzma_ret ret;
	for (;;) {
		strm.next_out = out;
		strm.avail_out = sizeof(out);
		ret = lzma_code(&strm, LZMA_RUN);
		if (ret == LZMA_BUF_ERROR)
			break;
		assert_lzma_ret(ret, LZMA_OK);
	}
	assert_uint_eq(strm.avail_in, 0);

	// Lower the limit so the cached Block decoder is released while the
	// worker thread itself remains on the stack of free threads.
	assert_lzma_ret(lzma_memlimit_set(&strm, 1u << 16), LZMA_OK);

	// Raise it again so Block 2 can be decoded in threaded mode.
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);

	// Continue with the rest of the same Stream (Block 2 + Index +
	// Stream Footer). The same worker thread must be reused.
	strm.next_in = same_stream_in + same_stream_block1_end;
	strm.avail_in = same_stream_in_size - same_stream_block1_end;
	do {
		strm.next_out = out;
		strm.avail_out = sizeof(out);
		ret = lzma_code(&strm, LZMA_FINISH);
	} while (ret == LZMA_OK);
	assert_lzma_ret(ret, LZMA_STREAM_END);
	lzma_end(&strm);
}
#endif


#if defined(HAVE_DECODERS)
// Reinitializing a decoder with a lower limit must not leave a filter chain
// from the previous life allocated outside the new accounting. This is
// verified with a counting allocator: after reinitialization the decoder
// must hold no more memory than a brand-new decoder created with the same
// (low) limit, even though the first life used a generous limit.
static void
test_memlimit_stream_decoder_reinit(void)
{
	// Reference footprint of a brand-new decoder under the low limit,
	// measured in isolation so the counters start from zero.
	mem_current = 0;
	mem_peak = 0;
	lzma_stream fresh = LZMA_STREAM_INIT;
	fresh.allocator = &counting_allocator;
	assert_lzma_ret(lzma_stream_decoder(&fresh, MEMLIMIT_TOO_LOW, 0),
			LZMA_OK);
	const size_t fresh_usage = mem_current;
	lzma_end(&fresh);
	assert_uint_eq(mem_current, 0);

	// First life: a generous limit decodes the whole file.
	mem_current = 0;
	mem_peak = 0;
	lzma_stream strm = LZMA_STREAM_INIT;
	strm.allocator = &counting_allocator;

	assert_lzma_ret(lzma_stream_decoder(&strm, MEMLIMIT_HIGH_ENOUGH, 0),
			LZMA_OK);
	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);

	// Reinitialize the same object with the very low limit. No Block
	// decoder from the previous life may remain hidden: the footprint
	// must not exceed that of a freshly initialized low-limit decoder.
	assert_lzma_ret(lzma_stream_decoder(&strm, MEMLIMIT_TOO_LOW, 0),
			LZMA_OK);
	assert_uint(mem_current, <=, fresh_usage);

	// The low limit is still enforced.
	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	// And raising it makes the decode finish again.
	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);
	lzma_end(&strm);
	assert_uint_eq(mem_current, 0);
}


#ifdef MYTHREAD_ENABLED
static void
test_memlimit_stream_decoder_mt_reinit(void)
{
	// Reference footprint of a brand-new decoder under the low limit.
	mem_current = 0;
	mem_peak = 0;
	lzma_stream fresh = LZMA_STREAM_INIT;
	fresh.allocator = &counting_allocator;
	lzma_mt low_mt = {
		.flags = 0,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = MEMLIMIT_TOO_LOW,
		.memlimit_stop = MEMLIMIT_TOO_LOW,
	};
	assert_lzma_ret(lzma_stream_decoder_mt(&fresh, &low_mt), LZMA_OK);
	const size_t fresh_usage = mem_current;
	lzma_end(&fresh);
	assert_uint_eq(mem_current, 0);

	mem_current = 0;
	mem_peak = 0;
	lzma_stream strm = LZMA_STREAM_INIT;
	strm.allocator = &counting_allocator;

	lzma_mt mt = {
		.flags = 0,
		.threads = 4,
		.timeout = 0,
		.memlimit_threading = UINT64_MAX,
		.memlimit_stop = MEMLIMIT_HIGH_ENOUGH,
	};

	// First life: decode fully, leaving cached Block decoders and
	// output buffers behind.
	assert_lzma_ret(lzma_stream_decoder_mt(&strm, &mt), LZMA_OK);
	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);

	// Reinitialize the same object with the very low limit. Every cache
	// from the previous life must be released and accounted for.
	assert_lzma_ret(lzma_stream_decoder_mt(&strm, &low_mt), LZMA_OK);
	assert_uint(mem_current, <=, fresh_usage);

	// The low limit is still enforced.
	strm.next_in = in;
	strm.avail_in = in_size;
	strm.next_out = out;
	strm.avail_out = sizeof(out);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_MEMLIMIT_ERROR);

	assert_lzma_ret(lzma_memlimit_set(&strm, MEMLIMIT_HIGH_ENOUGH),
			LZMA_OK);
	assert_lzma_ret(lzma_code(&strm, LZMA_FINISH), LZMA_STREAM_END);
	lzma_end(&strm);
	assert_uint_eq(mem_current, 0);
}
#endif
#endif


extern int
main(int argc, char **argv)
{
	tuktest_start(argc, argv);

	in = tuktest_file_from_srcdir("files/good-1-check-crc32.xz", &in_size);

	tuktest_run(test_memlimit_stream_decoder);
	tuktest_run(test_memlimit_stream_decoder_mt);
	tuktest_run(test_memlimit_alone_decoder);
	tuktest_run(test_memlimit_auto_decoder);
	tuktest_run(test_memlimit_stream_decoder_reinit);
#ifdef MYTHREAD_ENABLED
	tuktest_run(test_memlimit_stream_decoder_mt_reinit);
#endif
#if defined(MYTHREAD_ENABLED) && defined(HAVE_ENCODERS) && defined(HAVE_DECODERS)
	test_memlimit_setup_two_block_stream();
	tuktest_run(test_memlimit_stream_decoder_mt_continue);
	test_memlimit_setup_same_stream();
	tuktest_run(test_memlimit_stream_decoder_mt_lower_and_continue);
#endif

	return tuktest_end();
}
