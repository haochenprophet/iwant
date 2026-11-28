#include "fileHash.h"

#include <stdio.h>
#include <string.h>

#define FILE_HASH_CHUNK (1024*1024)

int CfileHash::my_init(void *p)
{
	this->name = "CfileHash";
	this->alias = "fileHash";
	return 0;
}

CfileHash::CfileHash()
{
	this->my_init();
}

CfileHash::~CfileHash()
{
}

struct file_sha256_ctx
{
	unsigned int h[8];
	unsigned long long total;
	unsigned char buffer[64];
	size_t buffered;
};

static unsigned int file_rotr(unsigned int x, unsigned int n)
{
	return (x>>n)|(x<<(32-n));
}

static const unsigned int file_sha256_k[64]=
{
	0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
	0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
	0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
	0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
	0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
	0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
	0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
	0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

static void file_sha256_init(file_sha256_ctx *ctx)
{
	ctx->h[0]=0x6a09e667u; ctx->h[1]=0xbb67ae85u; ctx->h[2]=0x3c6ef372u; ctx->h[3]=0xa54ff53au;
	ctx->h[4]=0x510e527fu; ctx->h[5]=0x9b05688cu; ctx->h[6]=0x1f83d9abu; ctx->h[7]=0x5be0cd19u;
	ctx->total=0;
	ctx->buffered=0;
}

static void file_sha256_block(file_sha256_ctx *ctx, const unsigned char *block)
{
	unsigned int w[64];
	unsigned int a,b,c,d,e,f,g,h;
	int i;

	for(i=0;i<16;i++)
	{
		w[i]=((unsigned int)block[i*4]<<24)|((unsigned int)block[i*4+1]<<16)|
		     ((unsigned int)block[i*4+2]<<8)|(unsigned int)block[i*4+3];
	}
	for(i=16;i<64;i++)
	{
		unsigned int s0=file_rotr(w[i-15],7)^file_rotr(w[i-15],18)^(w[i-15]>>3);
		unsigned int s1=file_rotr(w[i-2],17)^file_rotr(w[i-2],19)^(w[i-2]>>10);

		w[i]=w[i-16]+s0+w[i-7]+s1;
	}

	a=ctx->h[0]; b=ctx->h[1]; c=ctx->h[2]; d=ctx->h[3];
	e=ctx->h[4]; f=ctx->h[5]; g=ctx->h[6]; h=ctx->h[7];

	for(i=0;i<64;i++)
	{
		unsigned int s1=file_rotr(e,6)^file_rotr(e,11)^file_rotr(e,25);
		unsigned int ch=(e&f)^(~e&g);
		unsigned int t1=h+s1+ch+file_sha256_k[i]+w[i];
		unsigned int s0=file_rotr(a,2)^file_rotr(a,13)^file_rotr(a,22);
		unsigned int maj=(a&b)^(a&c)^(b&c);
		unsigned int t2=s0+maj;

		h=g; g=f; f=e; e=d+t1;
		d=c; c=b; b=a; a=t1+t2;
	}

	ctx->h[0]+=a; ctx->h[1]+=b; ctx->h[2]+=c; ctx->h[3]+=d;
	ctx->h[4]+=e; ctx->h[5]+=f; ctx->h[6]+=g; ctx->h[7]+=h;
}

static void file_sha256_update(file_sha256_ctx *ctx, const unsigned char *data, size_t size)
{
	size_t take;

	ctx->total+=size;
	if(ctx->buffered)
	{
		take=64-ctx->buffered;
		if(take>size) take=size;
		memcpy(ctx->buffer+ctx->buffered,data,take);
		ctx->buffered+=take;
		data+=take;
		size-=take;
		if(ctx->buffered==64)
		{
			file_sha256_block(ctx,ctx->buffer);
			ctx->buffered=0;
		}
	}
	while(size>=64)
	{
		file_sha256_block(ctx,data);
		data+=64;
		size-=64;
	}
	if(size)
	{
		memcpy(ctx->buffer,data,size);
		ctx->buffered=size;
	}
}

static void file_sha256_final(file_sha256_ctx *ctx, unsigned char out[32])
{
	unsigned long long bits=ctx->total*8;
	unsigned char pad[72];
	size_t pad_len;
	size_t total_save=(size_t)ctx->total;
	int i;

	memset(pad,0,sizeof(pad));
	pad[0]=0x80;
	pad_len=(ctx->buffered<56)?(56-ctx->buffered):(120-ctx->buffered);
	for(i=0;i<8;i++) pad[pad_len+i]=(unsigned char)((bits>>(56-8*i))&0xFF);

	file_sha256_update(ctx,pad,pad_len+8);
	ctx->total=(unsigned long long)total_save;

	for(i=0;i<8;i++)
	{
		out[i*4]=(unsigned char)((ctx->h[i]>>24)&0xFF);
		out[i*4+1]=(unsigned char)((ctx->h[i]>>16)&0xFF);
		out[i*4+2]=(unsigned char)((ctx->h[i]>>8)&0xFF);
		out[i*4+3]=(unsigned char)(ctx->h[i]&0xFF);
	}
}

int CfileHash::sha256_hex(char *f_name, char *out, size_t out_size)
{
	FILE *fp;
	file_sha256_ctx ctx;
	unsigned char buf[FILE_HASH_CHUNK];
	unsigned char digest[32];
	size_t n;
	static const char *hex="0123456789abcdef";
	int i;

	if(!f_name||!out||out_size<65) return -1;
	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }

	file_sha256_init(&ctx);
	while((n=fread(buf,1,sizeof(buf),fp))>0) file_sha256_update(&ctx,buf,n);
	fclose(fp);
	file_sha256_final(&ctx,digest);

	for(i=0;i<32;i++)
	{
		out[i*2]=hex[(digest[i]>>4)&0x0F];
		out[i*2+1]=hex[digest[i]&0x0F];
	}
	out[64]='\0';
	return 0;
}

int CfileHash::sha256(char *f_name)
{
	char hex[65];

	if(0!=CfileHash::sha256_hex(f_name,hex,sizeof(hex))) return -1;
	printf("%s  %s\n",hex,f_name);
	return 0;
}

int CfileHash::verify(char *f_name, char *expect)
{
	char hex[65];
	size_t i;
	size_t len;

	if(0!=CfileHash::sha256_hex(f_name,hex,sizeof(hex))) return -1;
	if(!expect) return -1;
	len=strlen(expect);
	if(len!=64){ printf("verify=FAIL (expect %d hex chars)\nexpect=%s\n",(int)len,expect); return 1; }
	for(i=0;i<64;i++)
	{
		char a=hex[i];
		char b=expect[i];

		if(a>='A'&&a<='F') a=(char)(a-'A'+'a');
		if(b>='A'&&b<='F') b=(char)(b-'A'+'a');
		if(a!=b) break;
	}
	if(i<64)
	{
		printf("verify=FAIL\nexpect=%s\nactual=%s\n",expect,hex);
		return 1;
	}
	printf("verify=OK\n");
	return 0;
}

//#define FILEHASH_TEST 0//1
#if FILEHASH_TEST
int main()
{
	CfileHash h; h.sha256((char *)"fileHash.cpp");
	return 0;
}
#endif
