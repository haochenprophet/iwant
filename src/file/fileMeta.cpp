#include "fileMeta.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#if WINDOWS_OS
#include <windows.h>
#endif

#if LINUX_OS
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <utime.h>
#include <fcntl.h>
#endif

#define FILE_META_DEPTH_MAX 128

int CfileMeta::my_init(void *p)
{
	this->name = "CfileMeta";
	this->alias = "fileMeta";
	return 0;
}

CfileMeta::CfileMeta()
{
	this->my_init();
}

CfileMeta::~CfileMeta()
{
}

static void print_time(const char *tag, long long seconds)
{
	char buf[32];
	time_t t=(time_t)seconds;
	struct tm *tmv=localtime(&t);

	if(tmv) strftime(buf,sizeof(buf),"%Y-%m-%d %H:%M:%S",tmv);
	else strcpy(buf,"?");
	printf("%s=%lld (%s)\n",tag,seconds,buf);
}

#if WINDOWS_OS
static int win_info(char *f_name, WIN32_FILE_ATTRIBUTE_DATA *info)
{
	if(!f_name) return -1;
	if(!GetFileAttributesExA(f_name,GetFileExInfoStandard,info)) return -1;
	return 0;
}

static long long win_time(FILETIME *t)//100ns since 1601 -> seconds since 1970
{
	unsigned long long v=((unsigned long long)t->dwHighDateTime<<32)|t->dwLowDateTime;
	return (long long)(v/10000000ULL)-11644473600LL;
}
#endif

#if LINUX_OS
static long long unix_time(time_t t)
{
	return (long long)t;
}
#endif

int CfileMeta::stat(char *f_name)
{
	if(!f_name) return -1;

#if WINDOWS_OS
	WIN32_FILE_ATTRIBUTE_DATA info;
	HANDLE h;
	BY_HANDLE_FILE_INFORMATION fi;
	int links=1;
	unsigned long long inode=0;

	if(0!=win_info(f_name,&info)) return -1;

	printf("name=%s\n",f_name);
	if(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
	{
		if(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) printf("type=junction\n");
		else printf("type=symlink\n");
	}
	else if(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) printf("type=directory\n");
	else printf("type=regular\n");
	printf("size=%llu\n",((unsigned long long)info.nFileSizeHigh<<32)|info.nFileSizeLow);
	printf("attr=0x%08lX\n",(unsigned long)info.dwFileAttributes);
	print_time("mtime",win_time(&info.ftLastWriteTime));
	print_time("atime",win_time(&info.ftLastAccessTime));
	print_time("ctime",win_time(&info.ftCreationTime));

	h=CreateFileA(f_name,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS,nullptr);
	if(h!=INVALID_HANDLE_VALUE)
	{
		if(GetFileInformationByHandle(h,&fi))
		{
			links=(int)fi.nNumberOfLinks;
			inode=((unsigned long long)fi.nFileIndexHigh<<32)|fi.nFileIndexLow;
		}
		CloseHandle(h);
	}
	printf("inode=%llu\n",inode);
	printf("links=%d\n",links);
	return 0;
#endif

#if LINUX_OS
	struct stat st;
	struct stat *p=&st;

	if(0!=::stat(f_name,p)) return -1;

	printf("name=%s\n",f_name);
	if(S_ISDIR(p->st_mode)) printf("type=directory\n");
	else if(S_ISLNK(p->st_mode)) printf("type=symlink\n");
	else if(S_ISREG(p->st_mode)) printf("type=regular\n");
	else printf("type=other\n");
	printf("size=%llu\n",(unsigned long long)p->st_size);
	printf("mode=0%o\n",(unsigned int)(p->st_mode&07777));
	printf("uid=%u\n",(unsigned int)p->st_uid);
	printf("gid=%u\n",(unsigned int)p->st_gid);
	printf("inode=%llu\n",(unsigned long long)p->st_ino);
	printf("links=%u\n",(unsigned int)p->st_nlink);
	print_time("mtime",unix_time(p->st_mtime));
	print_time("atime",unix_time(p->st_atime));
	print_time("ctime",unix_time(p->st_ctime));
	return 0;
#endif
}

int CfileMeta::type(char *f_name)
{
	if(!f_name) return -1;

#if WINDOWS_OS
	WIN32_FILE_ATTRIBUTE_DATA info;
	unsigned long attr;

	if(0!=win_info(f_name,&info)) return -1;
	attr=info.dwFileAttributes;
	if(attr&FILE_ATTRIBUTE_REPARSE_POINT)
	{
		if(attr&FILE_ATTRIBUTE_DIRECTORY) printf("junction\n");
		else printf("symlink\n");
	}
	else if(attr&FILE_ATTRIBUTE_DIRECTORY) printf("directory\n");
	else printf("regular\n");
	return 0;
#endif

#if LINUX_OS
	struct stat st;
	struct stat *p=&st;

	if(0!=::lstat(f_name,p)) return -1;
	if(S_ISDIR(p->st_mode)) printf("directory\n");
	else if(S_ISLNK(p->st_mode)) printf("symlink\n");
	else if(S_ISREG(p->st_mode)) printf("regular\n");
	else printf("other\n");
	return 0;
#endif
}

int CfileMeta::times(char *f_name, long long set_time, int set)
{
	if(!f_name) return -1;

#if WINDOWS_OS
	WIN32_FILE_ATTRIBUTE_DATA info;
	HANDLE h;
	FILETIME ft;
	unsigned long long v;

	if(0!=win_info(f_name,&info)) return -1;
	print_time("mtime",win_time(&info.ftLastWriteTime));
	print_time("atime",win_time(&info.ftLastAccessTime));
	print_time("ctime",win_time(&info.ftCreationTime));
	if(!set) return 0;
	if(set_time<0||set_time>253402300799LL) return -1;//guard FILETIME overflow

	h=CreateFileA(f_name,FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,nullptr);
	if(h==INVALID_HANDLE_VALUE) return -1;
	v=(unsigned long long)((set_time+11644473600LL)*10000000ULL);
	ft.dwLowDateTime=(DWORD)(v&0xFFFFFFFF);
	ft.dwHighDateTime=(DWORD)(v>>32);
	if(!SetFileTime(h,nullptr,nullptr,&ft)) { CloseHandle(h); return -1; }
	CloseHandle(h);
	return 0;
#endif

#if LINUX_OS
	struct stat st;

	if(0!=::stat(f_name,&st)) return -1;
	print_time("mtime",unix_time(st.st_mtime));
	print_time("atime",unix_time(st.st_atime));
	print_time("ctime",unix_time(st.st_ctime));
	if(!set) return 0;
	if(set_time<0||set_time>253402300799LL) return -1;
	{
		struct utimbuf ut;
		ut.actime=st.st_atime;
		ut.modtime=(time_t)set_time;
		if(0!=::utime(f_name,&ut)) return -1;
	}
	return 0;
#endif
}

int CfileMeta::chmod(char *f_name, int mode)
{
	if(!f_name) return -1;
	if(mode<0||mode>07777) return -1;

#if WINDOWS_OS
	unsigned long attr;

	attr=GetFileAttributesA(f_name);
	if(attr==INVALID_FILE_ATTRIBUTES) return -1;
	if(mode&0200) attr&=~FILE_ATTRIBUTE_READONLY;
	else attr|=FILE_ATTRIBUTE_READONLY;
	if(!SetFileAttributesA(f_name,attr)) return -1;
	return 0;
#endif

#if LINUX_OS
	if(0!=::chmod(f_name,(mode_t)mode)) return -1;
	return 0;
#endif
}

int CfileMeta::truncate(char *f_name, size_t size)
{
	if(!f_name) return -1;
	if(size>(size_t)0x7FFFFFFFFFFFFFFFULL) return -1;

#if WINDOWS_OS
	HANDLE h;
	LARGE_INTEGER li;

	h=CreateFileA(f_name,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,nullptr);
	if(h==INVALID_HANDLE_VALUE) return -1;
	li.QuadPart=(LONGLONG)size;
	if(!SetFilePointerEx(h,li,nullptr,FILE_BEGIN)) { CloseHandle(h); return -1; }
	if(!SetEndOfFile(h)) { CloseHandle(h); return -1; }
	CloseHandle(h);
	return 0;
#endif

#if LINUX_OS
	if(0!=::truncate(f_name,(off_t)size)) return -1;
	return 0;
#endif
}

int CfileMeta::touch(char *f_name)
{
	if(!f_name) return -1;

#if WINDOWS_OS
	HANDLE h;
	FILETIME ft;
	SYSTEMTIME st;

	h=CreateFileA(f_name,FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,
		FILE_ATTRIBUTE_NORMAL,nullptr);
	if(h==INVALID_HANDLE_VALUE) return -1;
	GetSystemTime(&st);
	if(!SystemTimeToFileTime(&st,&ft)){ CloseHandle(h); return -1; }
	SetFileTime(h,nullptr,&ft,&ft);//last access + last write = now
	CloseHandle(h);
	return 0;
#endif

#if LINUX_OS
	int fd;

	fd=::open(f_name,O_WRONLY|O_CREAT,0644);
	if(fd<0) return -1;
	::close(fd);
	if(0!=::utime(f_name,nullptr)) return -1;
	return 0;
#endif
}

int CfileMeta::is_dir(char *f_name)
{
#if WINDOWS_OS
	unsigned long attr;

	attr=GetFileAttributesA(f_name);
	if(attr==INVALID_FILE_ATTRIBUTES) return 0;
	return (attr&FILE_ATTRIBUTE_DIRECTORY)?1:0;
#endif

#if LINUX_OS
	struct stat st;

	if(0!=::stat(f_name,&st)) return 0;
	return S_ISDIR(st.st_mode)?1:0;
#endif
}

int CfileMeta::scan_du(char *dir, unsigned long long *total, int depth)
{
	char path[1024];
	int len;

	if(depth>FILE_META_DEPTH_MAX) return -1;//cycle guard
#if WINDOWS_OS
	WIN32_FIND_DATAA data;
	HANDLE h;
	char pattern[1024];

	len=snprintf(pattern,sizeof(pattern),"%s\\*",dir);
	if(len<0||(size_t)len>=sizeof(pattern)) return -1;
	h=FindFirstFileA(pattern,&data);
	if(h==INVALID_HANDLE_VALUE) return -1;
	do
	{
		int is_dir;

		if(0==strcmp(data.cFileName,".")||0==strcmp(data.cFileName,"..")) continue;
		is_dir=(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)?1:0;
		if(is_dir&&(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) is_dir=0;//junction: do not follow
		len=snprintf(path,sizeof(path),"%s\\%s",dir,data.cFileName);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		if(is_dir) this->scan_du(path,total,depth+1);
		else *total+=(((unsigned long long)data.nFileSizeHigh<<32)|data.nFileSizeLow);
	}while(FindNextFileA(h,&data));
	FindClose(h);
	return 0;
#endif

#if LINUX_OS
	DIR *d;
	struct dirent *e;
	struct stat st;

	d=::opendir(dir);
	if(!d) return -1;
	while((e=::readdir(d)))
	{
		if(0==strcmp(e->d_name,".")||0==strcmp(e->d_name,"..")) continue;
		len=snprintf(path,sizeof(path),"%s/%s",dir,e->d_name);
		if(len<0||(size_t)len>=sizeof(path)) continue;
		if(0!=::lstat(path,&st)) continue;
		if(S_ISDIR(st.st_mode)) this->scan_du(path,total,depth+1);
		else if(S_ISREG(st.st_mode)) *total+=(unsigned long long)st.st_size;
	}
	::closedir(d);
	return 0;
#endif
}

int CfileMeta::du(char *dir, unsigned long long *total)
{
	unsigned long long sum=0;
	int ret;

	if(!dir) return -1;
	ret=this->scan_du(dir,&sum,0);
	if(total) *total=sum;
	printf("du=%llu\t%s\n",sum,dir);
	return ret;
}

//#define FILEMETA_TEST 0//1
#if FILEMETA_TEST
int main()
{
	CfileMeta m; m.stat((char *)"fileMeta.cpp");
	return 0;
}
#endif
