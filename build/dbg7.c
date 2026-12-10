#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <lzma.h>
int main(int argc,char**argv){
	FILE*f=fopen(argv[1],"rb");fseek(f,0,2);size_t cs=ftell(f);fseek(f,0,0);
	uint8_t*comp=malloc(cs); if(fread(comp,1,cs,f)!=cs)return 2; fclose(f);
	lzma_index *idx=NULL; size_t ip=0; uint64_t lim=UINT64_MAX;
	lzma_ret r=lzma_index_buffer_decode(&idx,&lim,NULL,comp,&ip,cs);
	printf("index decode ret=%d\n",r);
	if(r==LZMA_OK){
		lzma_index_iter it; lzma_index_iter_init(&it,idx);
		int b=0;
		while(!lzma_index_iter_next(&it,LZMA_INDEX_ITER_BLOCK)){
			printf(" block %d unpadded=%llu uncomp=%llu\n",b++,
				(unsigned long long)it.block.unpadded_size,
				(unsigned long long)it.block.uncompressed_size);
		}
		lzma_index_end(idx,NULL);
	}
	return 0;
}
