#include "filePath.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

#if WINDOWS_OS
#include <windows.h>
#endif

#if LINUX_OS
#include <unistd.h>
#include <stdlib.h>
#endif

#define FILE_PATH_MAX 4096

int CfilePath::my_init(void *p)
{
	this->name = "CfilePath";
	this->alias = "filePath";
	return 0;
}

CfilePath::CfilePath()
{
	this->my_init();
}

CfilePath::~CfilePath()
{
}

static int is_sep(char ch)
{
	return (ch=='/'||ch=='\\')?1:0;
}

int CfilePath::basename(char *path)
{
	char *p;

	if(!path) return -1;
	p=path+strlen(path);
	while(p>path&&is_sep(*(p-1))) p--;//skip trailing separators
	{
		char *start=p;

		while(start>path&&!is_sep(*(start-1))) start--;
		if(start==p){ printf("/\n"); return 0; }
		printf("%.*s\n",(int)(p-start),start);
	}
	return 0;
}

int CfilePath::dirname(char *path)
{
	char *p;
	size_t len;

	if(!path) return -1;
	len=strlen(path);
	while(len>1&&is_sep(path[len-1])) len--;
	p=(char *)path+len;
	while(p>path&&!is_sep(*(p-1))) p--;
	if(p==path){ printf(".\n"); return 0; }
	if(p==path+1){ printf("/\n"); return 0; }
	if(p==path+3&&path[1]==':'){ printf("%c:%c\n",path[0],path[2]); return 0; }
	p--;
	while(p>path&&is_sep(*(p-1))&&p-2>path) p--;
	printf("%.*s\n",(int)(p-path),path);
	return 0;
}

int CfilePath::ext(char *path)
{
	char *p;
	char *dot=nullptr;

	if(!path) return -1;
	p=path;
	while(*p)
	{
		if(is_sep(*p)) dot=nullptr;
		else if(*p=='.') dot=p;
		p++;
	}
	if(dot&&dot!=path) printf("%s\n",dot+1);
	else printf("\n");
	return 0;
}

int CfilePath::join(char *dir, char *name)
{
	size_t len;

	if(!dir||!name) return -1;
	if(0==dir[0]){ printf("%s\n",name); return 0; }
	len=strlen(dir);
#if WINDOWS_OS
	if(is_sep(dir[len-1])) printf("%s%s\n",dir,name);
	else printf("%s\\%s\n",dir,name);
#else
	if(is_sep(dir[len-1])) printf("%s%s\n",dir,name);
	else printf("%s/%s\n",dir,name);
#endif
	return 0;
}

int CfilePath::normalize(char *path)
{
	char buf[FILE_PATH_MAX];
	char out[FILE_PATH_MAX];
	char *part[256];
	int npart=0;
	int absolute=0;
	int i,start=0;
	char drive[4]="";
	size_t used=0;

	if(!path||!path[0]){ printf(".\n"); return 0; }
	strncpy(buf,path,sizeof(buf)-1);
	buf[sizeof(buf)-1]='\0';
	for(i=0;buf[i];i++) if(buf[i]=='\\') buf[i]='/';

	if(isalpha((unsigned char)buf[0])&&buf[1]==':')
	{
		drive[0]=buf[0];
		drive[1]=':';
		drive[2]='\0';
		start=2;
	}
	if(buf[start]=='/'){ absolute=1; start++; }

	while(buf[start])
	{
		char *tok;

		while(buf[start]=='/') start++;
		if(!buf[start]) break;
		tok=buf+start;
		while(buf[start]&&buf[start]!='/') start++;
		if(buf[start]) buf[start++]='\0';

		if(0==strcmp(tok,".")) continue;
		if(0==strcmp(tok,".."))
		{
			if(npart>0&&0!=strcmp(part[npart-1],"..")) npart--;
			else if(!absolute)
			{
				if(npart>=255){ printf("Error:too many path components\n"); return -1; }
				part[npart++]=tok;
			}
			continue;
		}
		if(npart>=255){ printf("Error:too many path components\n"); return -1; }
		part[npart++]=tok;
	}

	if(drive[0])
	{
		size_t dlen=strlen(drive);

		if(dlen+2>=sizeof(out)){ printf("Error:path too long\n"); return -1; }
		memcpy(out,drive,dlen);
		used=dlen;
	}
	if(absolute)
	{
		if(used+1>=sizeof(out)){ printf("Error:path too long\n"); return -1; }
		out[used++]='/';
	}
	for(i=0;i<npart;i++)
	{
		size_t tlen=strlen(part[i]);

		if(used+tlen+2>=sizeof(out)){ printf("Error:path too long\n"); return -1; }
		if(used>0&&out[used-1]!='/') out[used++]='/';
		memcpy(out+used,part[i],tlen);
		used+=tlen;
	}
	if(0==used) out[used++]='.';
	out[used]='\0';
#if WINDOWS_OS
	{
		size_t k;

		for(k=0;k<used;k++) if(out[k]=='/') out[k]='\\';
	}
#endif
	printf("%s\n",out);
	return 0;
}

int CfilePath::realpath(char *path)
{
	if(!path) return -1;
#if WINDOWS_OS
	{
	char full[FILE_PATH_MAX];

	if(!GetFullPathNameA(path,sizeof(full),full,nullptr)) return -1;
	{
		HANDLE h=CreateFileA(full,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,
			OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);

		if(h!=INVALID_HANDLE_VALUE)
		{
			char final[FILE_PATH_MAX];
			DWORD n=GetFinalPathNameByHandleA(h,final,sizeof(final),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);

			CloseHandle(h);
			if(n>0&&n<sizeof(final))
			{
				if(0==strncmp(final,"\\\\?\\UNC\\",8)) printf("\\\\%s\n",final+8);
				else if(0==strncmp(final,"\\\\?\\",4)) printf("%s\n",final+4);
				else printf("%s\n",final);
				return 0;
			}
		}
	}
	printf("%s\n",full);
	return 0;
	}
#endif

#if LINUX_OS
	{
		char *r=::realpath(path,nullptr);

		if(!r) return -1;
		printf("%s\n",r);
		free(r);
	}
	return 0;
#endif
}

int CfilePath::temp(char *path)
{
	static unsigned int counter=0;
	char buf[FILE_PATH_MAX];
	int len;

	if(!path) return -1;
#if WINDOWS_OS
	len=snprintf(buf,sizeof(buf),"%s.tmp.%lu.%u",path,(unsigned long)GetCurrentProcessId(),++counter);
#else
	len=snprintf(buf,sizeof(buf),"%s.tmp.%ld.%u",path,(long)getpid(),++counter);
#endif
	if(len<0||(size_t)len>=sizeof(buf)) return -1;
	printf("%s\n",buf);
	return 0;
}

//#define FILEPATH_TEST 0//1
#if FILEPATH_TEST
int main()
{
	CfilePath p; p.normalize((char *)"a/../filePath.cpp");
	return 0;
}
#endif
