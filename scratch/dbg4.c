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
	// One stream, two blocks (block_size = half the input), known sizes.
	lzma_mt emt={.threads=1,.block_size=chunk,.filters=f,.check=LZMA_CHECK_CRC32};
	uint8_t comp[512u<<10];
	lzma_stream e=LZMA_STREAM_INIT; lzma_stream_encoder_mt(&e,&emt);
	e.next_in=raw;e.avail_in=n;e.next_out=comp;e.avail_out=sizeof(comp);
	lzma_ret r; do{r=lzma_code(&e,LZMA_FINISH);}while(r==LZMA_OK);
	size_t cs=sizeof(comp)-e.avail_out; lzma_end(&e);
	printf("encoded one 2-block stream: %zu bytes\n",cs);

	lzma_stream d=LZMA_STREAM_INIT;
	lzma_mt mt={.flags=0,.threads=1,.timeout=0,.memlimit_threading=UINT64_MAX,.memlimit_stop=2u<<20};
	lzma_stream_decoder_mt(&d,&mt);
	// Feed only the first block's worth isn't trivial; feed whole stream but
	// stop after the first block boundary by limiting output calls until
	// memusage stabilizes. Simpler: decode until first block cached.
	d.next_in=comp;d.avail_in=cs;uint8_t out[8192];
	// Run until the worker is idle (BUF_ERROR means fully drained at end of
	// stream, but we want mid-stream). Use LZMA_RUN with partial input:
	d.avail_in = cs/2; // likely inside block 2 header region; instead feed all
	d.avail_in = cs;
	for(;;){d.next_out=out;d.avail_out=sizeof(out);r=lzma_code(&d,LZMA_RUN);
		if(r==LZMA_BUF_ERROR||r==LZMA_STREAM_END)break;}
	printf("decode phase ret=%d memusage=%zu\n",r,(size_t)lzma_memusage(&d));
	return 0;
}
