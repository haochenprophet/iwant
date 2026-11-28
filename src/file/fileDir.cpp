#include "fileDir.h"

#include <stdio.h>
#include <string.h>

#if WINDOWS_OS
#include <windows.h>
#include <direct.h>
#endif

#if LINUX_OS
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#endif

#define FILE_DIR_PATH 1024
#define FILE_DIR_DEPTH_MAX 128

int CfileDir::my_init(void *p)
{
	this->name = "CfileDir";
	this->alias = "fileDir";
	return 0;
}

CfileDir::CfileDir()
{
	this->my_init();
}

CfileDir::~CfileDir()
{
}

int CfileDir::match(char *name, char *pattern)//iterative wildcard match with backtrack
{
	char *n=name;
	char *p=pattern;
	char *star=nullptr;
	char *mark=nullptr;

	if(!name||!pattern) return 0;
	while(*n)
	{
		if(*p=='?'||*p==*n){ n++; p++; continue; }
		if(*p=='*'){ star=p++; mark=n; continue; }
		if(star){ p=star+1; n=++mark; continue; }
		return 0;
	}
	while(*p=='*') p++;
	return (*p=='\0')?1:0;
}

int CfileDir::mkdir(char *dir, int recursive)
{
	char path[FILE_DIR_PATH];
	size_t i,len;

	if(!dir) return -1;
#if WINDOWS_OS
	if(0!=_mkdir(dir))
#else
	if(0!=::mkdir(dir,0755))
#endif
	{
		if(!recursive) return -1;
		len=strlen(dir);
		if(len>=sizeof(path)) return -1;
		memcpy(path,dir,len+1);
		for(i=0;i<len;i++)
		{
			if(path[i]!='/'&&path[i]!='\\') continue;
			if(i==0) continue;
			if(i==2&&path[1]==':') continue;//drive
			{
				char saved=path[i];

				path[i]='\0';
#if WINDOWS_OS
				_mkdir(path);
#else
				::mkdir(path,0755);
#endif
				path[i]=saved;
			}
		}
#if WINDOWS_OS
		if(0!=_mkdir(dir))
		{
			unsigned long attr;

			attr=GetFileAttributesA(dir);
			if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)) return 0;//-p: exists is ok
			return -1;
		}
#else
		if(0!=::mkdir(dir,0755))
		{
			struct stat st;

			if(0==::stat(dir,&st)&&S_ISDIR(st.st_mode)) return 0;//-p: exists is ok
			return -1;
		}
#endif
	}
	return 0;
}

int CfileDir::rmdir(char *dir)
{
	if(!dir) return -1;
#if WINDOWS_OS
	if(!RemoveDirectoryA(dir)) return -1;
#else
	if(0!=::rmdir(dir)) return -1;
#endif
	return 0;
}

int CfileDir::walk_one(char *dir, int depth, int tree_mode)
{
	int count=0;
	int len;
	char path[FILE_DIR_PATH];

	if(depth>FILE_DIR_DEPTH_MAX) return -1;//depth/cycle guard
#if WINDOWS_OS
	WIN32_FIND_DATAA data;
	HANDLE h;
	char pattern[FILE_DIR_PATH];

	len=snprintf(pattern,sizeof(pattern),"%s\\*",dir);
	if(len<0||(size_t)len>=sizeof(pattern)) return -1;
	h=FindFirstFileA(pattern,&data);
	if(h==INVALID_HANDLE_VALUE) return -1;
	do
	{
		int reparse=(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)?1:0;
		int is_dir;

		if(0==strcmp(data.cFileName,".")||0==strcmp(data.cFileName,"..")) continue;
		is_dir=((data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!reparse)?1:0;//junction: list, do not follow
		len=snprintf(path,sizeof(path),"%s\\%s",dir,data.cFileName);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		if(tree_mode)
		{
			int i;

			for(i=0;i<depth;i++) printf("  ");
			printf("%s%s\n",data.cFileName,is_dir?"/":(reparse?"@":""));
		}
		else printf("%s\n",path);
		count++;
		if(is_dir) count+=this->walk_one(path,depth+1,tree_mode);
	}while(FindNextFileA(h,&data));
	FindClose(h);
	return count;
#endif

#if LINUX_OS
	DIR *d;
	struct dirent *e;
	struct stat st;

	d=::opendir(dir);
	if(!d) return -1;
	while((e=::readdir(d)))
	{
		int is_dir=0;
		int is_link=0;

		if(0==strcmp(e->d_name,".")||0==strcmp(e->d_name,"..")) continue;
		len=snprintf(path,sizeof(path),"%s/%s",dir,e->d_name);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		if(0==::lstat(path,&st))
		{
			is_dir=S_ISDIR(st.st_mode)?1:0;
			is_link=S_ISLNK(st.st_mode)?1:0;
		}
		if(tree_mode)
		{
			int i;

			for(i=0;i<depth;i++) printf("  ");
			printf("%s%s\n",e->d_name,is_dir?"/":(is_link?"@":""));
		}
		else printf("%s\n",path);
		count++;
		if(is_dir) count+=this->walk_one(path,depth+1,tree_mode);
	}
	::closedir(d);
	return count;
#endif
}

int CfileDir::walk(char *dir)
{
	if(!dir) return -1;
	printf("%s\n",dir);
	return this->walk_one(dir,1,0);
}

int CfileDir::tree(char *dir)
{
	if(!dir) return -1;
	printf("%s\n",dir);
	return this->walk_one(dir,1,1);
}

int CfileDir::glob(char *dir, char *pattern)
{
	int count=0;
	int len;
	char path[FILE_DIR_PATH];

	if(!dir||!pattern) return -1;
#if WINDOWS_OS
	WIN32_FIND_DATAA data;
	HANDLE h;
	char scan[FILE_DIR_PATH];

	len=snprintf(scan,sizeof(scan),"%s\\*",dir);
	if(len<0||(size_t)len>=sizeof(scan)) return -1;
	h=FindFirstFileA(scan,&data);
	if(h==INVALID_HANDLE_VALUE) return -1;
	do
	{
		if(0==strcmp(data.cFileName,".")||0==strcmp(data.cFileName,"..")) continue;
		if(!CfileDir::match(data.cFileName,pattern)) continue;
		len=snprintf(path,sizeof(path),"%s\\%s",dir,data.cFileName);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		printf("%s\n",path);
		count++;
	}while(FindNextFileA(h,&data));
	FindClose(h);
	return count;
#endif

#if LINUX_OS
	DIR *d;
	struct dirent *e;

	d=::opendir(dir);
	if(!d) return -1;
	while((e=::readdir(d)))
	{
		if(0==strcmp(e->d_name,".")||0==strcmp(e->d_name,"..")) continue;
		if(!CfileDir::match(e->d_name,pattern)) continue;
		len=snprintf(path,sizeof(path),"%s/%s",dir,e->d_name);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		printf("%s\n",path);
		count++;
	}
	::closedir(d);
	return count;
#endif
}

//#define FILEDIR_TEST 0//1
#if FILEDIR_TEST
int main()
{
	CfileDir d; d.walk((char *)".");
	return 0;
}
#endif
