// Check single-threaded stream decoder reinit cache visibility.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <lzma.h>

static size_t g_cur = 0;
static void *ca(void *o, size_t n, size_t s){(void)o;size_t t=n*s+16;void*p=malloc(t);*(size_t*)p=t;g_cur+=t;return (char*)p+16;}
static void cf(void *o, void *p){(void)o;if(!p)return;char*b=(char*)p-16;g_cur-=*(size_t*)b;free(b);}
static lzma_allocator A = { .alloc=ca, .free=cf };

int main(int argc, char **argv)
{
	FILE *f=fopen(argv[1],"rb");fseek(f,0,SEEK_END);size_t n=ftell(f);fseek(f,0,SEEK_SET);
	uint8_t *in=malloc(n); if(fread(in,1,n,f)!=n)return 2; fclose(f);

	// First life: huge limit, decode fully (allocates a big block decoder).
	lzma_stream s = LZMA_STREAM_INIT; s.allocator=&A;
	lzma_stream_decoder(&s, UINT64_MAX, 0);
	s.next_in=in; s.avail_in=n;
	lzma_ret r; uint8_t *out=malloc(64u<<20);
	do { s.next_out=out; s.avail_out=64u<<20; r=lzma_code(&s,LZMA_FINISH);} while(r==LZMA_OK);
	printf("1st decode=%d g_cur=%zu\n", r, g_cur);

	// Reinit the SAME object with a tiny limit.
	lzma_stream_decoder(&s, 4096, 0);
	printf("after reinit limit=4096: g_cur=%zu memusage()=%zu memlimit_get()=%zu\n",
			g_cur, (size_t)lzma_memusage(&s), (size_t)lzma_memlimit_get(&s));
	// Try to decode: expect MEMLIMIT and a sufficient reported value.
	s.next_in=in; s.avail_in=n;
	do { s.next_out=out; s.avail_out=64u<<20; r=lzma_code(&s,LZMA_FINISH);} while(r==LZMA_OK);
	printf("2nd decode=%d memusage()=%zu\n", r, (size_t)lzma_memusage(&s));
	lzma_end(&s);
	printf("after end g_cur=%zu\n", g_cur);
	return 0;
}
