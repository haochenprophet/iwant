
#include "fileAllot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <sys/types.h>
#endif

CfileMem::CfileMem()
{
	this->clear();
}

void CfileMem::clear()
{
	this->current = 0;
	this->end = 0;
	this->empty = true;
	this->file_size = 0;
	this->read_size = 0;
	this->start = 0;
}

int CfileAllot::my_init(void *p)
{
	this->name = "CfileAllot";
	this->alias = "fileAllot";
	return 0;
}

CfileAllot::CfileAllot()
{
	this->my_init();
	this->clear();
}

CfileAllot::CfileAllot(char * fname)
{
	this->my_init();
	this->clear();
	this->allot(fname,&this->file_m);
}

CfileAllot::CfileAllot(FILE * fp)
{
	this->my_init();
	this->clear();
	this->allot(fp,&this->file_m);
}

CfileAllot::~CfileAllot()
{
	this->freeMe();
}

void CfileAllot::freeMe()
{
	this->freeMe(&this->file_m);
}

void CfileAllot::freeMe(CfileMem *p)
{
	if(p->start){
		free(p->start);
		p->clear();
	}
}

void CfileAllot::clear()
{
	this->file_m.clear();
}

void CfileAllot::clear(CfileMem *p) //clear Allot
{
	p->clear();
}

int CfileAllot::allot(FILE *fp)
{
	return this->allot(fp,&this->file_m);
}

static int file_allot_seek(FILE *fp, long long offset, int origin)
{
#if WINDOWS_OS
	return _fseeki64(fp, offset, origin);
#else
	return fseeko(fp, (off_t)offset, origin);
#endif
}

static long long file_allot_tell(FILE *fp)
{
#if WINDOWS_OS
	return _ftelli64(fp);
#else
	return (long long)ftello(fp);
#endif
}

int CfileAllot::allot(FILE *fp,CfileMem * p)
{
	if (p->start) this->freeMe(p); //check!

	if((p->file_size=fsize(fp))==(size_t)EOF) return 1;//error 1
	if(p->file_size>0){p->empty=false;}
	if(p->file_size>=(size_t)-1) return 1;//file_size+1 would overflow
	if((p->start=(char*)malloc(p->file_size+1))==NULL) return 2;//error 2

	clearerr(fp);
	if(0!=file_allot_seek(fp,0,SEEK_SET)){ this->freeMe(p); return 4; }//Set Filepoint (64-bit offset)
	p->read_size=fread(p->start,1,p->file_size,fp);
	p->end=p->start+p->read_size;
	p->current=p->start;
	*p->end='\0'; //end file to 0

	if(ferror(fp)!=0) return 3;//error 3
	return 0;
}

int CfileAllot::allot(char *fname)
{
	return this->allot(fname,&this->file_m);
}

int CfileAllot::allot(char *fname,CfileMem * p)
{
	FILE *fp;
	if(!(fp=fopen(fname,"rb"))){
		printf("Error:can not open the %s file.\n",fname);
		return EOF;
	}
	int ret=this->allot(fp,p);
	fclose(fp);
	return ret;
}

size_t CfileAllot::fsize(FILE *fp)
{	
	long long pos;

	if(0!=file_allot_seek(fp,0,SEEK_END)) return (size_t)EOF;
	pos=file_allot_tell(fp);
	if(pos<0) return (size_t)EOF;
	if((unsigned long long)pos>(unsigned long long)(size_t)-1) return (size_t)EOF;
	return (size_t)pos;//64-bit file size on Windows/Linux (Windows long is 32-bit)
}

void CfileAllot::display(CfileMem *p,bool binary)
{
	char *cp;
	for(cp=p->start;cp<p->end;cp++) 
	{
		if(binary) printf("%02X ",*cp);
		else printf("%c",*cp);
	}
}

void CfileAllot::display(bool binary)
{
	this->display(&this->file_m,binary);
}

void CfileAllot::display(char *cp, size_t count, bool binary)
{
	size_t i;
	for (i = 0;i<count;i++)
	{
		if (binary) printf("%02X ", cp[i]);
		else printf("%c", cp[i]);
	}
}

int CfileAllot::token(const char *delimit)
{
	if(!this->file_m.start) return -1;
	char * token = strtok(this->file_m.start,delimit); //C4996
	while( token != NULL )// While there are tokens in "string"
	{
		//printf( " %s\n", token );//test	 ok	
		token = strtok(NULL,delimit); // Get next token
		if(token>=this->file_m.end) token=NULL;
	}
	return 0;
}

int CfileAllot::token()
{
	return this->token("\n\r");
}

//#define FILEALLOT_TEST 0//1
#if FILEALLOT_TEST
int main()
{
	CfileAllot fallot((char *)"fileAllot.cpp");
	fallot.display(false);//Round 060: explicit arg avoids overload ambiguity
	return 0;
}
#endif
