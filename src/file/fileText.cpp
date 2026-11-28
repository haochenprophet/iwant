#include "fileText.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#if LINUX_OS
#include <sys/types.h>
#endif

#define FILE_TEXT_CHUNK (64*1024)
#define FILE_TEXT_LINE_MAX (1024*1024)

static int file_seek(FILE *fp, long long offset, int origin)//64bit seek: long is 32bit on Windows
{
#if WINDOWS_OS
	return _fseeki64(fp,offset,origin);
#else
	return fseeko(fp,(off_t)offset,origin);
#endif
}

static long long file_tell(FILE *fp)
{
#if WINDOWS_OS
	return _ftelli64(fp);
#else
	return (long long)ftello(fp);
#endif
}

int CfileText::my_init(void *p)
{
	this->name = "CfileText";
	this->alias = "fileText";
	return 0;
}

CfileText::CfileText()
{
	this->my_init();
}

CfileText::~CfileText()
{
}

char * CfileText::find_bytes(char *buffer, size_t size, char *pattern, size_t pattern_size, size_t start)
{
	char *hit;
	size_t left;

	if(!buffer||!pattern||pattern_size==0) return nullptr;
	if(start>=size||pattern_size>size-start) return nullptr;

	while(start+pattern_size<=size)
	{
		left=size-pattern_size-start+1;
		hit=(char *)memchr(buffer+start,pattern[0],left);
		if(!hit) return nullptr;
		start=(size_t)(hit-buffer);
		if(0==memcmp(buffer+start,pattern,pattern_size)) return buffer+start;
		start++;
	}
	return nullptr;
}

int CfileText::head(char *f_name, size_t lines)
{
	FILE *fp;
	char buf[FILE_TEXT_CHUNK];
	size_t n,i,count=0;

	if(!f_name) return -1;
	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }

	while(count<lines&&(n=fread(buf,1,sizeof(buf),fp))>0)
	{
		for(i=0;i<n&&count<lines;i++)
		{
			putchar(buf[i]);
			if(buf[i]=='\n') count++;
		}
	}
	fclose(fp);
	return 0;
}

int CfileText::tail(char *f_name, size_t lines)
{
	FILE *fp;
	char buf[FILE_TEXT_CHUNK];
	long long size,pos,step;
	size_t n,i,count=0;

	if(!f_name) return -1;
	if(0==lines) return 0;//explicit zero lines: print nothing
	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }

	if(0!=file_seek(fp,0,SEEK_END)){ fclose(fp); return -1; }
	size=file_tell(fp);
	pos=size;
	if(size>0)//skip the final newline : it terminates the last line
	{
		char last;

		if(0==file_seek(fp,size-1,SEEK_SET))
		{
			if(1==fread(&last,1,1,fp)&&last=='\n') pos=size-1;
		}
	}

	while(pos>0&&count<lines)
	{
		step=(pos>(long long)sizeof(buf))?(long long)sizeof(buf):pos;
		pos-=step;
		if(0!=file_seek(fp,pos,SEEK_SET)){ fclose(fp); return -1; }
		n=fread(buf,1,(size_t)step,fp);
		for(i=n;i>0;i--)
		{
			if(buf[i-1]!='\n') continue;
			count++;
			if(count>=lines){ pos+=(long long)i; break; }
		}
	}
	if(count<lines||pos<0) pos=0;
	if(0!=file_seek(fp,pos,SEEK_SET)){ fclose(fp); return -1; }
	while((n=fread(buf,1,sizeof(buf),fp))>0) fwrite(buf,1,n,stdout);
	fclose(fp);
	return 0;
}

int CfileText::wc(char *f_name)
{
	FILE *fp;
	char buf[FILE_TEXT_CHUNK];
	size_t n,i;
	unsigned long long bytes=0,lines_count=0,words=0;
	int in_word=0;

	if(!f_name) return -1;
	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }

	while((n=fread(buf,1,sizeof(buf),fp))>0)
	{
		bytes+=n;
		for(i=0;i<n;i++)
		{
			if(buf[i]=='\n') lines_count++;
			if(buf[i]==' '||buf[i]=='\t'||buf[i]=='\r'||buf[i]=='\n'||buf[i]=='\f'||buf[i]=='\v')
			{
				in_word=0;
			}
			else if(!in_word)
			{
				in_word=1;
				words++;
			}
		}
	}
	fclose(fp);
	printf("%llu %llu %llu %s\n",lines_count,words,bytes,f_name);
	return 0;
}

int CfileText::od(char *f_name, size_t offset, size_t length, size_t width)
{
	FILE *fp;
	unsigned char buf[16];
	size_t n,i;
	long long pos=(long long)offset;
	size_t remain=length;

	if(!f_name) return -1;
	if((unsigned long long)offset>(unsigned long long)0x7FFFFFFFFFFFFFFFULL) return -1;
	if(0==width||width>sizeof(buf)) width=16;
	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }
	if(0!=file_seek(fp,pos,SEEK_SET)){ fclose(fp); return -1; }

	while(remain>0)
	{
		size_t want=remain<width?remain:width;

		n=fread(buf,1,want,fp);
		if(0==n) break;
		printf("%08llX ",(unsigned long long)pos);
		for(i=0;i<width;i++)
		{
			if(i<n) printf("%02X ",buf[i]);
			else printf("   ");
		}
		printf(" |");
		for(i=0;i<n;i++) putchar((buf[i]>=0x20&&buf[i]<0x7F)?buf[i]:'.');
		printf("|\n");
		pos+=(long long)n;
		remain-=n;
		if(n<want) break;
	}
	fclose(fp);
	return 0;
}

int CfileText::grep_match(FILE *fp, const char *pattern, size_t pattern_size, std::vector<size_t> *hits)
{
	char buf[FILE_TEXT_CHUNK];
	std::string carry;
	size_t total=0,n,from,pos;
	char *hit;

	carry.reserve(pattern_size*2);
	while((n=fread(buf,1,sizeof(buf),fp))>0)
	{
		carry.append(buf,n);
		from=0;
		while((hit=CfileText::find_bytes(&carry[0],carry.size(),(char *)pattern,pattern_size,from)))
		{
			pos=(size_t)(hit-&carry[0]);
			hits->push_back(total+pos);
			from=pos+1;
			if(hits->size()>=100000) return 0;
		}
		total+=carry.size();
		if(pattern_size>1)
		{
			size_t keep=pattern_size-1;

			if(carry.size()>keep)
			{
				total-=keep;
				carry.erase(0,carry.size()-keep);
			}
		}
		else
		{
			total-=carry.size();
			carry.clear();
		}
	}
	return 0;
}

int CfileText::grep(char *f_name, char *pattern)
{
	FILE *fp;
	std::vector<size_t> hits;
	std::string line;
	char buf[FILE_TEXT_CHUNK];
	size_t n,i,pattern_size,hit_index=0,pos=0;
	unsigned long long line_no=1;
	int line_hit=0;
	int line_cut=0;

	if(!f_name||!pattern) return -1;
	pattern_size=strlen(pattern);
	if(0==pattern_size) return -1;

	fp=fopen(f_name,"rb");
	if(!fp){ printf("Error:can not open the %s file.\n",f_name); return -1; }
	this->grep_match(fp,pattern,pattern_size,&hits);
	rewind(fp);

	while((n=fread(buf,1,sizeof(buf),fp))>0)
	{
		for(i=0;i<n;i++)
		{
			while(hit_index<hits.size()&&hits[hit_index]==pos)
			{
				line_hit=1;
				hit_index++;
			}
			if(buf[i]=='\n')
			{
				if(line_hit)
				{
					if(!line.empty()&&line[line.size()-1]=='\r') line.resize(line.size()-1);
					printf("%llu:%s%s\n",line_no,line.c_str(),line_cut?"...":"");
				}
				line.clear();
				line_cut=0;
				line_no++;
				line_hit=0;
				pos++;
				continue;
			}
			if(line.size()<FILE_TEXT_LINE_MAX) line.push_back(buf[i]);
			else line_cut=1;//bound memory on files without newline
			pos++;
		}
	}
	if(line_hit&&(!line.empty()||line_cut)) printf("%llu:%s%s\n",line_no,line.c_str(),line_cut?"...":"");
	fclose(fp);

	if(hits.empty()) return 1;
	return 0;
}

int CfileText::cmp(char *f_name_a, char *f_name_b)
{
	FILE *fa,*fb;
	char *ba,*bb;
	size_t na,nb;
	unsigned long long pos=0;
	int ret=0;

	if(!f_name_a||!f_name_b) return -1;
	ba=(char *)malloc(1<<20);
	bb=(char *)malloc(1<<20);
	if(!ba||!bb){ free(ba); free(bb); return -1; }

	fa=fopen(f_name_a,"rb");
	fb=fopen(f_name_b,"rb");
	if(!fa||!fb)
	{
		if(fa) fclose(fa);
		if(fb) fclose(fb);
		free(ba); free(bb);
		printf("Error:can not open file.\n");
		return -1;
	}

	while(1)
	{
		na=fread(ba,1,1<<20,fa);
		nb=fread(bb,1,1<<20,fb);
		{
			size_t min=na<nb?na:nb;
			size_t i;

			if(min&&0!=memcmp(ba,bb,min))
			{
				for(i=0;i<min;i++)
				{
					if(ba[i]!=bb[i])
					{
						printf("differ at %llu (0x%02X vs 0x%02X)\n",pos+i,
							(unsigned char)ba[i],(unsigned char)bb[i]);
						break;
					}
				}
				ret=1;
				break;
			}
		}
		pos+=na;
		if(na!=nb){ printf("differ at %llu (size)\n",pos); ret=1; break; }
		if(na==0) break;
	}

	fclose(fa);
	fclose(fb);
	free(ba);
	free(bb);
	if(0==ret) printf("same\n");
	return ret;
}

//#define FILETEXT_TEST 0//1
#if FILETEXT_TEST
int main()
{
	CfileText t; t.wc((char *)"fileText.cpp");
	return 0;
}
#endif
