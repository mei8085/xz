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

	// Decode the index to find the first block's on-disk size.
	lzma_index *idx=NULL; size_t ip=0;
	uint64_t idxlim=UINT64_MAX;
	r=lzma_index_buffer_decode(&idx,&idxlim,NULL,comp,&ip,cs);
	if(r!=LZMA_OK){printf("index decode %d\n",r);return 1;}
	lzma_index_iter it; lzma_index_iter_init(&it,idx);
	lzma_index_iter_next(&it,LZMA_INDEX_ITER_BLOCK);
	uint64_t block1_disk = (it.block.unpadded_size + 3) & ~(lzma_vli)3;
	size_t prefix = 12 + (size_t)block1_disk; // after stream header
	printf("block1 unpadded=%llu disk=%llu prefix=%zu total=%zu\n",
		(unsigned long long)it.block.unpadded_size,
		(unsigned long long)block1_disk,prefix,cs);
	lzma_index_end(idx,NULL);

	// Decode only the prefix (block 1), same stream, threads=1.
	lzma_stream d=LZMA_STREAM_INIT;
	lzma_mt mt={.flags=0,.threads=1,.timeout=0,.memlimit_threading=UINT64_MAX,.memlimit_stop=2u<<20};
	lzma_stream_decoder_mt(&d,&mt);
	d.next_in=comp;d.avail_in=prefix;uint8_t out[8192];
	for(;;){d.next_out=out;d.avail_out=sizeof(out);r=lzma_code(&d,LZMA_RUN);
		if(r==LZMA_BUF_ERROR)break; if(r!=LZMA_OK){printf("phase1 %d\n",r);return 1;}}
	printf("block1 drained memusage=%zu\n",(size_t)lzma_memusage(&d));
	// Lower limit: frees the cached worker decoder.
	r=lzma_memlimit_set(&d,1u<<16);
	printf("lower -> %d memusage=%zu\n",r,(size_t)lzma_memusage(&d));
	lzma_memlimit_set(&d,2u<<20);
	// Now feed block 2 + index + footer on the SAME stream (no reinit).
	d.next_in=comp+prefix;d.avail_in=cs-prefix;
	for(;;){d.next_out=out;d.avail_out=sizeof(out);r=lzma_code(&d,LZMA_FINISH);
		if(r==LZMA_STREAM_END)break; if(r!=LZMA_OK){printf("phase2 FAIL %d\n",r);return 2;}}
	printf("phase2 STREAM_END OK\n");
	lzma_end(&d);
	return 0;
}
