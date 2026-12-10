#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <lzma.h>
int main(void){
	srand(1);
	const size_t chunk=64u<<10; uint8_t raw[2*chunk];
	for(size_t i=0;i<2*chunk;i++) raw[i]=(uint8_t)(rand()>>16);
	uint8_t comp[512u<<10]; size_t pos=0, first=0;
	uint32_t dicts[2]={1u<<16,1u<<20};
	for(int s=0;s<2;s++){
		lzma_options_lzma o; lzma_lzma_preset(&o,LZMA_PRESET_DEFAULT);o.dict_size=dicts[s];
		lzma_filter f[2]={{.id=LZMA_FILTER_LZMA2,.options=&o},{.id=LZMA_VLI_UNKNOWN}};
		lzma_stream e=LZMA_STREAM_INIT; lzma_stream_encoder(&e,f,LZMA_CHECK_CRC32);
		e.next_in=raw+s*chunk;e.avail_in=chunk;e.next_out=comp+pos;e.avail_out=sizeof(comp)-pos;
		lzma_ret r; do{r=lzma_code(&e,LZMA_FINISH);}while(r==LZMA_OK);
		pos=sizeof(comp)-e.avail_out; if(s==0)first=pos; lzma_end(&e);
	}
	lzma_stream d=LZMA_STREAM_INIT;
	lzma_mt mt={.flags=LZMA_CONCATENATED,.threads=4,.timeout=0,.memlimit_threading=UINT64_MAX,.memlimit_stop=2u<<20};
	lzma_stream_decoder_mt(&d,&mt);
	d.next_in=comp;d.avail_in=first;uint8_t o[8192];lzma_ret r;
	do{d.next_out=o;d.avail_out=sizeof(o);r=lzma_code(&d,LZMA_RUN);}while(r==LZMA_OK&&d.avail_in!=0);
	// Drain until no progress (worker idle, queue empty).
	for(;;){d.next_out=o;d.avail_out=sizeof(o);r=lzma_code(&d,LZMA_RUN);
		if(r==LZMA_BUF_ERROR)break; if(r!=LZMA_OK){printf("unexpected %d\n",r);return 1;}}
	printf("drained: ret=%d memusage=%zu\n",r,(size_t)lzma_memusage(&d));
	printf("  set(65536)=%d memusage_after=%zu\n",lzma_memlimit_set(&d,1u<<16),(size_t)lzma_memusage(&d));
	printf("  set(32768)=%d memusage_after=%zu\n",lzma_memlimit_set(&d,1u<<15),(size_t)lzma_memusage(&d));
	return 0;
}
