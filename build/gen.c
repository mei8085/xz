#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <lzma.h>
int main(void){srand(1);size_t chunk=64u<<10,n=2*chunk;uint8_t*raw=malloc(n);
for(size_t i=0;i<n;i++)raw[i]=(uint8_t)(rand()>>16);
lzma_options_lzma o;lzma_lzma_preset(&o,LZMA_PRESET_DEFAULT);o.dict_size=1u<<16;
lzma_filter f[2]={{.id=LZMA_FILTER_LZMA2,.options=&o},{.id=LZMA_VLI_UNKNOWN}};
lzma_mt emt={.threads=1,.block_size=chunk,.filters=f,.check=LZMA_CHECK_CRC32};
uint8_t comp[512u<<10];lzma_stream e=LZMA_STREAM_INIT;lzma_stream_encoder_mt(&e,&emt);
e.next_in=raw;e.avail_in=n;e.next_out=comp;e.avail_out=sizeof(comp);lzma_ret r;
do{r=lzma_code(&e,LZMA_FINISH);}while(r==LZMA_OK);
size_t cs=sizeof(comp)-e.avail_out;lzma_end(&e);fwrite(comp,1,cs,stdout);return 0;}
