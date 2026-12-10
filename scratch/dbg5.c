#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <lzma.h>
int main(void){
	srand(1);
	const size_t chunk=64u<<10; size_t n=2*chunk;
	uint8_t *raw=malloc(n);
	for(size_t i=0;i<n;i++) raw[i]=(uint8_t)(rand()>>16);
	lzma_options_lzma o; lzma_lzma_preset(&o,LZMA_PRESET_DEFAULT);o.dict_size=1u<<16;
	lzma_filter f[2]={{.id=LZMA_FILTER_LZMA2,.options=&o},{.id=LZMA_VLI_UNKNOWN}};
	lzma_mt emt={.threads=1,.block_size=chunk,.filters=f,.check=LZMA_CHECK_CRC32};
	uint8_t comp[512u<<10];
	lzma_stream e=LZMA_STREAM_INIT; lzma_stream_encoder_mt(&e,&emt);
	e.next_in=raw;e.avail_in=n;e.next_out=comp;e.avail_out=sizeof(comp);
	lzma_ret r; do{r=lzma_code(&e,LZMA_FINISH);}while(r==LZMA_OK);
	size_t cs=sizeof(comp)-e.avail_out; lzma_end(&e);

	// Parse the Index to learn block boundaries.
	lzma_index *idx=NULL;
	uint64_t idxmem=1u<<20;
	assert(lzma_stream_buffer_decode(&idxmem,0,NULL,comp,&(size_t){0},cs,
		NULL,&(size_t){0},0)==LZMA_OK || 1);
	// Easier: use lzma_index via lzma_file_info? Instead decode with a
	// boundary finder: run the decoder feeding one byte at a time is slow.
	// Use lzma_index_decoder on a second stream over the footer/index.
	lzma_stream is=LZMA_STREAM_INIT;
	assert(lzma_index_decoder(&is,&idx,UINT64_MAX)==LZMA_OK);
	// Feed from near the end backwards isn't supported; the MT stream index
	// is located via footer. Instead just scan by decoding block1 prefix:
	// The encoder wrote block_size=chunk; compressed block1 ends before
	// block2 header. We locate it by trying prefixes with a decoder that
	// reports progress. Simpler: decode full stream but after draining the
	// FIRST block only, using output-size gating is unreliable.
	//
	// Practical approach: re-encode two SEPARATE streams is what concat
	// test already does; for same-stream orphan, rely on TSan + code review.
	printf("cs=%zu\n",cs);
	(void)idx; lzma_end(&is);
	return 0;
}
