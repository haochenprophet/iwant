#include "file.h"
#include "fileTree.h"
#include "file_action.i" //action_tab
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include "algorithm/replace.h"
#include "algorithm/insert.h"
#include "math/crc.h"
#include "math/md5.h"
#include "path/path.h"
#include "text/text_line.h"

#if WINDOWS_OS
#include <windows.h>
#include <io.h>
#endif

#if LINUX_OS
#include <unistd.h>
#endif

//create a same-directory temp file exclusively: CREATE_NEW / O_EXCL, retry with counter
//the predictable-name + fopen("wb") pattern would let another process pre-place a link
static FILE * file_temp_open(char *target, char *temp, size_t temp_size)
{
	unsigned int i;
	int len;

	if(!target||!temp||temp_size<32) return nullptr;
	for(i=0;i<1000;i++)
	{
#if WINDOWS_OS
		HANDLE h;
		int fd;
		FILE *fp;

		len=snprintf(temp,temp_size,"%s.tmp.%lu.%u",target,(unsigned long)GetCurrentProcessId(),i);
		if(len<0||(size_t)len>=temp_size) return nullptr;
		h=CreateFileA(temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
		if(h==INVALID_HANDLE_VALUE)
		{
			DWORD e=GetLastError();

			if(e==ERROR_FILE_EXISTS||e==ERROR_ALREADY_EXISTS) continue;
			return nullptr;
		}
		fd=_open_osfhandle((intptr_t)h,_O_BINARY|_O_WRONLY);
		if(fd<0){ CloseHandle(h); DeleteFileA(temp); return nullptr; }
		fp=_fdopen(fd,"wb");
		if(!fp){ _close(fd); DeleteFileA(temp); return nullptr; }
		return fp;
#else
		int fd;
		FILE *fp;

		len=snprintf(temp,temp_size,"%s.tmp.%ld.%u",target,(long)getpid(),i);
		if(len<0||(size_t)len>=temp_size) return nullptr;
		fd=open(temp,O_WRONLY|O_CREAT|O_EXCL,0600);
		if(fd<0)
		{
			if(errno==EEXIST) continue;
			return nullptr;
		}
		fp=fdopen(fd,"wb");
		if(!fp){ close(fd); unlink(temp); return nullptr; }
		return fp;
#endif
	}
	return nullptr;
}

int Cfile::my_init(void* p)
{
	this->name = "Cfile";
	this->alias = "file";
	this->src_file = nullptr;//swap command
	this->target_file = nullptr;//swap command
	this->fname_left = nullptr;
	this->fname_right = nullptr;
	this->diff_file = (char * )"diff.log";
	this->crc_func = nullptr;
	this->display_type = DisplayType::string;
	this->swap_start = 0;
	this->swap_size = 0;
	this->s_output_fname = (char*)"out_file";
	this->recursive = 0;
	this->s_offset = 0;
	this->s_size = (size_t)-1;
	this->s_time = 0;
	return 0;
}

Cfile::Cfile()
{
	this->my_init();
}

Cfile::Cfile(char* fname)
{
	this->my_init();
	this->f_read(fname);
}

Cfile::~Cfile()
{
	if(this->ap_fs.is_open()) this->ap_fs.close();//Cfile::f_append
}

int Cfile::is_exist(char *filename)
{
	if(!filename) return -1;

	int ret=0;
	std::fstream fs;
	fs.open (filename, std::fstream::in);
	if(fs.good()) ret =1;
	fs.close();
	if (this->silent == 0) std::cout << "is_exist=" << ret << endl;
	return ret;
}

int Cfile::is_exist()
{
	if(this->f_name.empty()) return -1;
	return this->is_exist((char *)this->f_name.c_str());	
}

int Cfile::f_append(char *filename,char * ap_str)
{
	if( !(filename && ap_str) ) return -1;

	if(!this->ap_fs.is_open()) 
	{
		this->ap_fs.open (filename, std::fstream::out | std::fstream::app);//append/create
		if(!this->ap_fs.is_open()) return -1;//open fail
	}

	this->ap_fs << ap_str;
	this->ap_fs.flush();
	if(!this->ap_fs.good())
	{
		this->ap_fs.close();
		return -1;//write fail
	}
	this->ap_fs.close();
	return 0;
}

int Cfile::f_append(string *filename, string *ap_str)
{
	if (filename->empty()|| ap_str->empty()) return -1;
	return this->f_append((char *)filename->c_str(), ap_str->c_str());
}

int Cfile::f_append(string filename, char * ap_str)
{
	if (filename.empty()) return -1;
	return this->f_append((char *)filename.c_str(), ap_str);
}

int Cfile::f_append(char *filename, string ap_str)
{
	if (filename==nullptr|| ap_str.empty()) return -1;
	return this->f_append(filename, ap_str.c_str());
}


size_t Cfile::f_size(char *f_name)
{
	std::ifstream is (f_name, std::ifstream::binary);
	std::streamoff off;
	size_t len;

	if (!is)
	{
		if(this->silent==0) printf("Error:can not open the %s file.\n",f_name);
		return (size_t)-1;
	}
	is.seekg (0, is.end);
	off=is.tellg();
	is.close();
	if(off<0) return (size_t)-1;//tellg error (e.g. directory)
	if((unsigned long long)off>(unsigned long long)(size_t)-1) return (size_t)-1;
	len=(size_t)off;
	if(this->silent==0) std::cout << f_name << " size=" << len << endl;
	return len;
}

size_t Cfile::f_size()
{
	if(this->addr) return this->size;//f_read() already knows exact size
	if(this->f_name.empty()) return (size_t)-1;
	return this->f_size((char *)this->f_name.c_str());
}

int Cfile::f_read(char *f_name) //this->size = bytes read ; addr[size]='\0'
{
	std::ifstream is (f_name, std::ifstream::binary);
	std::streamoff off;
	size_t len;
	size_t got;

	if (!is) return -1;

	is.seekg (0, is.end);
	off=is.tellg();
	if(off<0){ is.close(); return -1; }//tellg error: do not build a huge length
	if((unsigned long long)off>(unsigned long long)(size_t)-1){ is.close(); return -1; }//file does not fit size_t (32-bit)
	len=(size_t)off;
	if(len==(size_t)-1){ is.close(); return -1; }//len+1 would overflow

	this->allot(len+1,FileData_T,MY_MEMORY_REALLOT); // get size of file for allot memory

	if(nullptr==this->addr)
	{
		is.close();
		return -1;
	}

	is.seekg (0, is.beg);
	is.read (this->addr,len);// read data as a block:
	got=(size_t)is.gcount();

	if (got<len)
	{
		std::cout << "error: only " << got << " could be read" << endl;
		this->error++;
	}

	this->addr[got]='\0';
	this->size=got;
	is.close();

	return 0;
}

int Cfile::f_read()
{
	if(this->f_name.empty()) return -1;
	return this->f_read((char *)this->f_name.c_str());
}

int Cfile::checksum(char* f_name,unsigned int * sum)
{
	unsigned long long check_sum = 0;

	if(0!=this->f_read(f_name)) return -1;

	for (size_t i = 0; i < this->size; i++)
	{
		check_sum += (unsigned char) this->addr[i];
	}
	if (sum != nullptr) * sum = (unsigned int)(check_sum & 0xFFFFFFFFu);
	if(this->silent==0)printf("check_sum=0x%016llX\n", check_sum);
	return 0;
}

int Cfile::checksum()
{
	if (this->f_name.empty()) return -1;
	return this->checksum((char*)this->f_name.c_str());
}

int Cfile::crc(char* f_name,char * crc_func , unsigned int* chk_crc)
{
	unsigned int check_crc = 0;
	int ret = -1;

	if (0 != this->f_read(f_name)) return -1;
	Ccrc crc;
	//int Ccrc::execute(char* func_name, uint8_t * data, size_t length, uint32_t * crc)
	if (crc_func == nullptr)
	{
		ret=crc.execute((char*)"crc32", (uint8_t*)this->addr, (size_t)this->size, (uint32_t*)&check_crc);
	}
	else
	{
		ret = crc.execute(crc_func, (uint8_t*)this->addr, (size_t)this->size, (uint32_t*)&check_crc);
	}
	
	if (ret != 0) return ret;

	if (chk_crc != nullptr) *chk_crc = check_crc;
	if (this->silent == 0)printf("check_crc=0x%08X\n", check_crc);
	return ret;
}

int Cfile::crc(char* crc_func)
{
	if (this->f_name.empty()) return -1;
	return this->crc((char*)this->f_name.c_str(), crc_func);
}

int Cfile::md5(char* f_name)
{
	int ret;
	Cmd5 md5;
	this->before_md5(); //check before display information
	ret=md5.file(f_name);
	md5.display(false);
	if (0 != this->after_md5()) { printf("\n"); }//check after display information
	return ret;
}

int Cfile::md5()
{
	return this->md5((char*)this->f_name.c_str());
}

int Cfile::before_md5(void * p)
{
	if (this->before == nullptr && p == nullptr) { return -1; }
	if (p != nullptr) { printf("%s", (char*)p); }
	if (this->before != nullptr) { printf("%s", (char*)this->before); }
	return 0;
}

int Cfile::after_md5(void* p)
{
	if (this->after == nullptr && p == nullptr) { return -1; }
	if (p != nullptr) { printf("%s\n", (char*)p); }
	if (this->after != nullptr) { printf("%s\n", (char*)this->after); }
	return 0;
}

int Cfile::cat(size_t start, size_t size, DisplayType t)
{
	if(0!=this->f_read()) return -1;
	if(start>this->size)
	{
		printf("Error: start out of file size\n");
		return -1;
	}
	if (size == (size_t)-1 || size > this->size - start) size = this->size - start;
	if (0==size) return 0;
	//static int display(uint8_t * start, uint8_t * end, DisplayType t = DisplayType::string);
	Cdisplay::display((uint8_t*)(this->addr+ start), (uint8_t*)(this->addr + start + size), t);
	return 0;
}

int Cfile::cut(char *f_name,size_t start,size_t size,char *out_file)
{
	FILE *fp;
	size_t usize;

	if(!f_name||!out_file) return -1;
	if(0!=this->f_read(f_name)) return -1;
	if(start>this->size)
	{
		printf("Cfile::cut start out of file size\n");
		return -1;
	}

	if(size==(size_t)-1||size>this->size-start) size=this->size-start;
	usize=size;

	if (!this->silent)
	{
		printf("cut file:%s from=0x%08llX ", f_name, (unsigned long long)start);
		if(usize==this->size-start) printf("size=to_end ");
		else printf("size=0x%08llX ", (unsigned long long)usize);
		printf("out=%s\n", out_file);
	}

	if(!(fp=fopen(out_file,"wb"))){
		printf("Error:can not create the %s file.\n",out_file);
		return -1;
	}

	if(usize>0&&usize!=fwrite(this->addr+start,sizeof(char),usize,fp))
	{
		printf("Error:can not write the %s file.\n",out_file);
		fclose(fp);
		return -1;
	}
	fclose(fp);

	return (usize>(size_t)0x7FFFFFFF)?0x7FFFFFFF:(int)usize;
}

int Cfile::cut()
{
	return this->cut((char *)this->f_name.c_str(),this->s_offset,this->s_size,(char *)this->s_output_fname.c_str());
}

int Cfile::copy()
{
	return this->cut((char *)this->f_name.c_str(),0,(size_t)-1,(char *)this->s_output_fname.c_str());
}

int Cfile::copy(char* from, char* to)
{
	return this->cut(from, 0, (size_t)-1, to);
}

int Cfile::f_append(char * ap_str)
{
	if(this->f_name.empty()) return -1;
	return this->f_append((char *)this->f_name.c_str(),ap_str);
}

int Cfile::f_append(string * ap_str)
{
	return this->f_append((char *)ap_str->c_str());
}

char * Cfile::f_find(char *f_name,char * str,char *start)
{
	size_t offset;
	char *hit;

	if(!f_name||!str) return nullptr;
	if(this->size==0||this->f_name!=f_name)
	{
		if(this->f_read(f_name)) return nullptr;
	}

	if(this->addr==nullptr) return nullptr;
	if(start==nullptr) start=this->addr;
	if(start<this->addr||start>=(this->addr+this->size)) return nullptr;

	offset=(size_t)(start-this->addr);
	hit=CfileText::find_bytes(this->addr,this->size,str,strlen(str),offset);
	return hit;
}

char * Cfile::f_find(char * str,char *start)
{
	return this->f_find((char *)this->f_name.c_str(),str,start);
}

int Cfile::find(char * dir, char * term)
{
	Cpath p;
	printf("dir=%s\\%s\n", dir, term?term:"");
	p.list(dir, term, 0, 1, 1);
	p.display();//test ok
	return 0;
}

int Cfile::list(char* dir, char* term)
{
	return this->find(dir, term);
}

int Cfile::find_relpace(char* dir, char* term,char * find,char* target)
{
	Cpath p;
	printf("dir=%s\\%s\n", dir, term?term:"");
	p.list(dir, term, 0, 1, 1);
//	p.display();//test ok
	p.execute(this);
	return 0;
}

// c/c++ function : return_type [space] <func_name> [space] (...)

int Cfile::is_exist_func(char *f_name,char *func_name,int dispaly)
{
	char *cp=nullptr;
	size_t len=strlen(func_name);

	while(1)
	{
			cp=this->f_find(f_name,func_name,cp);
		if(!cp) return 0;

		if( cp==this->addr || (*(cp-1)!=' '&&*(cp-1)!='\t') )
		{
			cp+=len;continue;
		}

		if(dispaly) std::cout<<cp<<endl;
		cp+=len;

		if(*(cp)=='(') return 1;//c/c++ function
		for(;*cp==' '||*cp=='\t';cp++);
		if(*cp=='(') return 1;
	}
	return 0; 
}

int Cfile::func(void *p)
{
	if(!p) return -1;

	if (this->action == (ACTION_T)FileAtcion::fr|| this->action == (ACTION_T)FileAtcion::find_replace)
	{
	//	OUT_LINE;//test ok
		Creplace r;
		//argv[0]=exe ,[1]=fr [2]=dir,[3]=term,[4]=find string ,[5]=target string 
	#if WINDOWS_OS
		r.replace((wchar_t*) p, (wchar_t*) p, (char*)this->cmd.argv[4], (char*)this->cmd.argv[5]);
	#endif

	#if LINUX_OS
		r.replace((char*)p, (char*)p, (char*)this->cmd.argv[4], (char*)this->cmd.argv[5]);
	#endif
		return 0;
	}

	if (this->action == (ACTION_T)FileAtcion::read || this->action == (ACTION_T)FileAtcion::cat)
	{
		return this->f_read((char*)p);
	}
	return 0;

}

int Cfile::create(void *p)
{
	if (p == nullptr)
	{
		if (this->f_name.empty()) return -1;
		this->ap_fs.open(this->f_name.c_str(), std::fstream::in | std::fstream::out | std::fstream::trunc);
		if(!this->ap_fs.is_open()) return -1;
		this->ap_fs.close();
		return 0;
	}

	char *filename = (char *)p;
	this->f_name = filename;
	this->ap_fs.open(filename, std::fstream::in | std::fstream::out | std::fstream::trunc);
	if(!this->ap_fs.is_open()) return -1;
	this->ap_fs.close();
	return 0;
}

int Cfile::rm (char * filename)
{
	if(filename==nullptr) filename=(char *)this->f_name.c_str();
	
	//printf("filename=%s\n",filename);//test ok

	if( remove(filename) != 0 )
	{
		printf( "Error deleting file :%s\n",filename);
		return -1;
	}
	return 0;
}

int Cfile::rn(char * oldname , char * newname )//rename
{
	if(oldname==nullptr) oldname = (char * )this->f_name.c_str();
	if(newname==nullptr) newname = (char *) this->s_output_fname.c_str();

	if(0!= rename( oldname , newname ))
	{
		printf( "Error renaming file :%s ",oldname);
		return -1;
	}
	return 0;
}
//return 0: equivalent 1: not equivalent -1:error not compare
int Cfile::compare(char* fname_left, char* fname_right)// compare file 1 and file 2 if or not equivalent
{
	size_t left_size=f_size(fname_left);
	size_t right_size = f_size(fname_right);

	if(left_size==(size_t)-1||right_size==(size_t)-1) return -1;//missing/unreadable
	if (left_size != right_size) return 1;
	//if (left_size == right_size)
	{
		Cfile left(fname_left);//file 1
		Cfile right(fname_right);//file 2

		if (nullptr==left.addr||nullptr==right.addr) return -1;
		if (left.size != right.size) return -1;

		for (size_t i = 0; i < left.size; i++)
		{
			if (left.addr[i] != right.addr[i]) return 1;
		}
	}

	return 0;
}

int Cfile::compare()// compare 
{
	if (this->fname_left == nullptr || this->fname_right == nullptr) return -1;
	//int Cfile::compare(char* fname_left, char* fname_right)
	int ret = this->compare(this->fname_left, this->fname_right);
	if(ret == 0)  printf("file : %s == %s\n", this->fname_left, this->fname_right);
	if(ret == 1)  printf("file : %s != %s\n", this->fname_left, this->fname_right);
	if(ret == -1) printf("Error occur when compare file : %s and %s\n", this->fname_left, this->fname_right);
	return ret;
}

int Cfile::different(char * fname_left, char * fname_right, char * diff_log_file)
{
	int ret = 0;
	Cfile left(fname_left);//file 1
	Cfile right(fname_right);//file 2

	if (nullptr==left.addr||nullptr==right.addr)
	{
		printf("Error:can not read %s or %s\n", fname_left?fname_left:"", fname_right?fname_right:"");
		return -1;
	}

	Ctext_line text_line_left;
	Ctext_line text_line_right;

	text_line_left.split_line(left.addr, left.addr + left.size);
	text_line_right.split_line(right.addr, right.addr + right.size);

//	text_line_left.display();//test
//	text_line_right.display(); //test
// 
	if (left.size == right.size)
	{
		for (size_t i = 0; i < left.size; i++)
		{
			if (left.addr[i] != right.addr[i]) { ret = 1; break; }
		}

		if (ret == 0) return 0; //file 1 == file 2
	}

	//file 1 != file 2 continue diff file 1 and file 2
	printf("%s vs %s\n", fname_left, fname_right);
	ret=text_line_left.diff(&text_line_right, diff_log_file);

//	printf("%s vs %s\n", this->fname_right, this->fname_left);
//	text_line_right.diff(&text_line_left);

	return ret;
}

int Cfile::different(char* diff_log_file)
{
	if (this->fname_left == nullptr || this->fname_right == nullptr) return -1;
	//int Cfile::compare(char* fname_left, char* fname_right)
	int ret = this->different(this->fname_left, this->fname_right,diff_log_file);
	if (ret == 0)  printf("file : %s == %s\n", this->fname_left, this->fname_right);
	if (ret == 1)  printf("file : %s != %s\n", this->fname_left, this->fname_right);
	if (ret == -1) printf("Error occur when compare file : %s and %s\n", this->fname_left, this->fname_right);
	return ret;
}

size_t Cfile::f_write(char* f_name,void *addr , size_t size)
{
	FILE* fp;
	size_t ret;

	if(!f_name||(size>0&&!addr)) return -1;
	if (!(fp = fopen(f_name, "wb"))) {
		printf("Error:can not create the %s file.\n", f_name);
		return -1;
	}
	ret=fwrite(addr,1, size, fp);
	if(size>0&&ret!=size){ fclose(fp); return -1; }
	fclose(fp);
	return ret;
}

size_t Cfile::f_write(char* f_name, uint8_t* start, uint8_t* end)
{
	if (end <= start) return -1;
	return this->f_write(f_name, (void*)start, (size_t)(end - start));
}

size_t Cfile::f_write(char* f_name)
{
	return this->f_write(f_name, this->addr, this->size);
}

int Cfile::f_write_atomic(char* f_name, void* addr, size_t size)//same dir temp file + atomic rename
{
	FILE *fp;
	char temp[1024];
	size_t put;

	if(!f_name||(size>0&&!addr)) return -1;
	fp=file_temp_open(f_name,temp,sizeof(temp));//CREATE_NEW / O_EXCL
	if(!fp) return -1;
	put=fwrite(addr,1,size,fp);
	if(put!=size||0!=fflush(fp)){ fclose(fp); remove(temp); return -1; }
#if WINDOWS_OS
	if(0!=_commit(_fileno(fp))){ fclose(fp); remove(temp); return -1; }
#else
	if(0!=fsync(fileno(fp))){ fclose(fp); remove(temp); return -1; }
#endif
	if(0!=fclose(fp)){ remove(temp); return -1; }
#if WINDOWS_OS
	if(!MoveFileExA(temp,f_name,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){ remove(temp); return -1; }
#else
	if(0!=rename(temp,f_name)){ remove(temp); return -1; }
#endif
	return 0;
}

//file[1] ... file[n] output : stream copy, no shell(command injection and space safe)
int Cfile::merge(int argc, char* argv[])
{
	FILE *out;
	FILE *in;
	char buf[64*1024];
	char temp[1024];
	size_t n;
	int i;

	if(argc<3) return -1;
	out=file_temp_open(argv[argc-1],temp,sizeof(temp));//CREATE_NEW / O_EXCL
	if(!out){ printf("Error:can not create a temp file for %s\n",argv[argc-1]); return -1; }

	for(i=1;i<argc-1;i++)
	{
		in=fopen(argv[i],"rb");
		if(!in){ printf("Error:can not open the %s file.\n",argv[i]); fclose(out); remove(temp); return -1; }
		while((n=fread(buf,1,sizeof(buf),in))>0)
		{
			if(n!=fwrite(buf,1,n,out)){ fclose(in); fclose(out); remove(temp); return -1; }
		}
		fclose(in);
	}

	if(0!=fflush(out)){ fclose(out); remove(temp); return -1; }
#if WINDOWS_OS
	if(0!=_commit(_fileno(out))){ fclose(out); remove(temp); return -1; }
#else
	if(0!=fsync(fileno(out))){ fclose(out); remove(temp); return -1; }
#endif
	if(0!=fclose(out)){ remove(temp); return -1; }

#if WINDOWS_OS
	if(!MoveFileExA(temp,argv[argc-1],MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){ remove(temp); return -1; }
#else
	if(0!=rename(temp,argv[argc-1])){ remove(temp); return -1; }
#endif
	return 0;
}

//main(argc >6) "argv[0]=replace argv[1]=<InFileName> argv[2]=<OutFileName> argv[3]=<find>  argv[4]<replace> argv[5]=<S/F>"
int Cfile::replace(int argc, char* argv[])
{
	Creplace r;
	if (argc < 6)//check input 
	{
		printf("The number of input parameters is less than the 'replace' or 'rp' command requirement.\n");
		return -1;
	}
	//int Creplace::replace(int argc, char* argv[])
	return r.replace(argc,argv);
}
///main(argc >7) argv[0]=insert argv[1]=<input_file> argv[2]=<output_file> argv[3]=<instert_data> argv[4]<data_type:F:file S:string>  argv[5]=<offset/linue_number/find_data>  argv[6]<L:linue_number O:insert_offset B:find_data Before A:find_data after>
int Cfile::insert(int argc, char* argv[])
{
	Cinsert i;
	if (argc < 7)//check input 
	{
		printf("The number of input parameters is less than the 'insert' or 'ins' command requirement.\n");
		return -1;
	}
	//int Cinsert::insert(int argc, char* argv[])//command line interface
	return i.insert(argc, argv);
}

int Cfile::swap(char* source_file, char* target_file, size_t start, size_t size, char* out_file) //src ==> target   to out_file
{
	Cfile src;
	Cfile target;
	FILE* fp;
	size_t write_size;

	if(!source_file||!target_file||!out_file) return -1;
	if (0 != src.f_read(source_file)) { printf("Error:can not open the %s file.\n",source_file); return -1; }
	if (0 != target.f_read(target_file)) { printf("Error:can not open the %s file.\n",target_file); return -1; }
	if(nullptr==src.addr||nullptr==target.addr) return -1;

	if (start > target.size ) { printf("Error: start out of target file size\n"); return -1; }
	if(size==(size_t)-1||size>src.size) size=src.size;//default: whole source
	if(size>target.size-start) size=target.size-start;

	if (!(fp = fopen(out_file, "wb"))) { 	//step 1 create outfile
		printf("Error:can not create the %s file.\n", out_file);
		return -1;
	}

	write_size = start;
	if(write_size&&write_size!=fwrite(target.addr, 1, write_size, fp)){ fclose(fp); return -1; }//step 2 write : [taget[0] , target[start])

	write_size = size;
	if(write_size&&write_size!=fwrite(src.addr, 1, write_size, fp)){ fclose(fp); return -1; }//step 3 write : [src[0] , src[size])

	write_size = target.size-start-size;
	if(write_size&&write_size!=fwrite(target.addr+start+size, 1, write_size, fp)){ fclose(fp); return -1; }//write : [target[start+src.size] , target[size])

	fclose(fp);
	return 0;
}

int Cfile::swap()
{
	if (this->src_file == nullptr || this->target_file == nullptr) { return -1; }
	return this->swap(this->src_file, this->target_file, this->swap_start, this->swap_size, (char *)this->s_output_fname.c_str());
}

int Cfile::do_action(void * a)
{
	if (this->action == (ACTION_T)FileAtcion::read) this->set_main_ret(this->cat());
	if (this->action == (ACTION_T)FileAtcion::cat) this->set_main_ret(this->cat(this->s_offset, this->s_size,this->display_type));
	if (this->action == (ACTION_T)FileAtcion::cut) this->set_main_ret(this->cut());
	if (this->action == (ACTION_T)FileAtcion::copy||this->action == (ACTION_T)FileAtcion::cp) this->set_main_ret(this->copy());
	if (this->action == (ACTION_T)FileAtcion::create||this->action == (ACTION_T)FileAtcion::add) this->set_main_ret(this->create());

	if (this->action == (ACTION_T)FileAtcion::remove||this->action == (ACTION_T)FileAtcion::rm|| \
		this->action == (ACTION_T)FileAtcion::_delete||this->action == (ACTION_T)FileAtcion::del) this->set_main_ret(this->rm());//remove

	if (this->action == (ACTION_T)FileAtcion::rename||this->action == (ACTION_T)FileAtcion::rn|| \
		this->action == (ACTION_T)FileAtcion::move||this->action == (ACTION_T)FileAtcion::mv) this->set_main_ret(this->rn());//rename
	if (this->action == (ACTION_T)FileAtcion::exist||this->action == (ACTION_T)FileAtcion::ex) this->set_main_ret(this->is_exist());
	if (this->action == (ACTION_T)FileAtcion::size || this->action == (ACTION_T)FileAtcion::sz)
	{
		size_t n=this->f_size();
		if(n==(size_t)-1) this->set_main_ret(-1);
		else if(n>(size_t)INT_MAX) this->set_main_ret(INT_MAX);
		else this->set_main_ret((int)n);
	}
	if (this->action == (ACTION_T)FileAtcion::merge || this->action == (ACTION_T)FileAtcion::merge_op) this->set_main_ret((int)this->merge(this->cmd.argc-1,&this->cmd.argv[1]));
	if (this->action == (ACTION_T)FileAtcion::replace || this->action == (ACTION_T)FileAtcion::rp) this->set_main_ret((int)this->replace(this->cmd.argc - 1, &this->cmd.argv[1]));
	if (this->action == (ACTION_T)FileAtcion::compare || this->action == (ACTION_T)FileAtcion::fc) this->set_main_ret((int)this->compare());
	if (this->action == (ACTION_T)FileAtcion::different || this->action == (ACTION_T)FileAtcion::diff) this->set_main_ret((int)this->different(this->diff_file));
	if (this->action == (ACTION_T)FileAtcion::insert || this->action == (ACTION_T)FileAtcion::ins) this->set_main_ret((int)this->insert(this->cmd.argc - 1, &this->cmd.argv[1]));
	if (this->action == (ACTION_T)FileAtcion::checksum || this->action == (ACTION_T)FileAtcion::chksum) this->set_main_ret((int)this->checksum());
	if (this->action == (ACTION_T)FileAtcion::crc) this->set_main_ret((int)this->crc(this->crc_func));
	if (this->action == (ACTION_T)FileAtcion::md5) this->set_main_ret((int)this->md5());
	if (this->action == (ACTION_T)FileAtcion::find || this->action == (ACTION_T)FileAtcion::fd) this->set_main_ret((int)this->find((char*)this->f_name.c_str(), this->s_term.empty()?nullptr:(char*)this->s_term.c_str()));
	if (this->action == (ACTION_T)FileAtcion::fr || this->action == (ACTION_T)FileAtcion::find_replace) this->set_main_ret((int)this->find_relpace(this->cmd.argv[2], this->cmd.argv[3], this->cmd.argv[4], this->cmd.argv[5]));
	if (this->action == (ACTION_T)FileAtcion::list || this->action == (ACTION_T)FileAtcion::dir || this->action == (ACTION_T)FileAtcion::ll || this->action == (ACTION_T)FileAtcion::ls) this->set_main_ret((int)this->list((char*)this->f_name.c_str(), this->s_term.empty()?nullptr:(char*)this->s_term.c_str()));
	if (this->action == (ACTION_T)FileAtcion::swap||this->action == (ACTION_T)FileAtcion::sw) this->set_main_ret((int)this->swap());

	//file capability map: write,append,truncate,touch
	if (this->action == (ACTION_T)FileAtcion::write) this->set_main_ret(this->f_write_atomic((char*)this->f_name.c_str(), (void*)this->s_data.c_str(), this->s_data.size()));
	if (this->action == (ACTION_T)FileAtcion::append) this->set_main_ret(this->f_append(&this->s_data));
	if (this->action == (ACTION_T)FileAtcion::truncate) { CfileMeta m; this->set_main_ret(m.truncate((char*)this->f_name.c_str(), this->s_size)); }
	if (this->action == (ACTION_T)FileAtcion::touch) { CfileMeta m; this->set_main_ret(m.touch((char*)this->f_name.c_str())); }

	//meta
	if (this->action == (ACTION_T)FileAtcion::stat) { CfileMeta m; this->set_main_ret(m.stat((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::type) { CfileMeta m; this->set_main_ret(m.type((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::times) { CfileMeta m; this->set_main_ret(m.times((char*)this->f_name.c_str(), this->s_time, (int)this->range_amount.data.l)); }
	if (this->action == (ACTION_T)FileAtcion::chmod) { CfileMeta m; this->set_main_ret(m.chmod((char*)this->f_name.c_str(), (int)this->range_start.data.l)); }
	if (this->action == (ACTION_T)FileAtcion::du) { CfileMeta m; this->set_main_ret(m.du((char*)this->f_name.c_str())); }

	//text
	if (this->action == (ACTION_T)FileAtcion::head) { CfileText t; this->set_main_ret(t.head((char*)this->f_name.c_str(), (size_t)this->range_amount.data.ull)); }
	if (this->action == (ACTION_T)FileAtcion::tail) { CfileText t; this->set_main_ret(t.tail((char*)this->f_name.c_str(), (size_t)this->range_amount.data.ull)); }
	if (this->action == (ACTION_T)FileAtcion::wc) { CfileText t; this->set_main_ret(t.wc((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::od) { CfileText t; this->set_main_ret(t.od((char*)this->f_name.c_str(), this->s_offset, this->s_size)); }
	if (this->action == (ACTION_T)FileAtcion::grep) { CfileText t; this->set_main_ret(t.grep((char*)this->f_name.c_str(), (char*)this->s_data.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::cmp) { CfileText t; this->set_main_ret(t.cmp((char*)this->f_name.c_str(), (char*)this->s_output_fname.c_str())); }

	//dir
	if (this->action == (ACTION_T)FileAtcion::mkdir) { CfileDir d; this->set_main_ret(d.mkdir((char*)this->f_name.c_str(), this->recursive)); }
	if (this->action == (ACTION_T)FileAtcion::rmdir) { CfileDir d; this->set_main_ret(d.rmdir((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::walk) { CfileDir d; this->set_main_ret(d.walk((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::tree)
	{
		CfileTree ft;
		int ret = -1;

		CfileTree::run_tree_cli(this->cmd.argc, this->cmd.argv, this->silent != 0, ret);
		this->set_main_ret(ret);
	}
	if (this->action == (ACTION_T)FileAtcion::ftree)
	{
		CfileTree ft;
		int ret = -1;

		CfileTree::run_ftree_cli(this->cmd.argc, this->cmd.argv, this->silent != 0, ret);
		this->set_main_ret(ret);
	}
	if (this->action == (ACTION_T)FileAtcion::glob) { CfileDir d; this->set_main_ret(d.glob((char*)this->f_name.c_str(), (char*)this->s_data.c_str())); }

	//hash
	if (this->action == (ACTION_T)FileAtcion::sha256) { CfileHash h; this->set_main_ret(h.sha256((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::verify) { CfileHash h; this->set_main_ret(h.verify((char*)this->f_name.c_str(), (char*)this->s_data.c_str())); }

	//path
	if (this->action == (ACTION_T)FileAtcion::realpath) { CfilePath p; this->set_main_ret(p.realpath((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::normalize) { CfilePath p; this->set_main_ret(p.normalize((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::basename) { CfilePath p; this->set_main_ret(p.basename((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::dirname) { CfilePath p; this->set_main_ret(p.dirname((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::ext) { CfilePath p; this->set_main_ret(p.ext((char*)this->f_name.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::join) { CfilePath p; this->set_main_ret(p.join((char*)this->f_name.c_str(), (char*)this->s_data.c_str())); }
	if (this->action == (ACTION_T)FileAtcion::temp) { CfilePath p; this->set_main_ret(p.temp((char*)this->f_name.c_str())); }
	//new commands: unified error text for silent workers
	if (this->main_return_value < 0 && !this->silent)
	{
		if (this->action == (ACTION_T)FileAtcion::stat || this->action == (ACTION_T)FileAtcion::type ||
			this->action == (ACTION_T)FileAtcion::times || this->action == (ACTION_T)FileAtcion::truncate ||
			this->action == (ACTION_T)FileAtcion::touch || this->action == (ACTION_T)FileAtcion::chmod ||
			this->action == (ACTION_T)FileAtcion::du || this->action == (ACTION_T)FileAtcion::mkdir ||
			this->action == (ACTION_T)FileAtcion::rmdir || this->action == (ACTION_T)FileAtcion::walk ||
			this->action == (ACTION_T)FileAtcion::glob)
			printf("Error:command failed on %s\n", this->f_name.c_str());
	}
	return 0;
}

//set file action parameter from user input command line 
//argv[0]=exe or system cmd , argv[1]=action , argv[2]= action parameter[1],  argv[3]= action parameter[2]  argv[4]= action parameter[3]  ..silent ; argc = index +1 
int Cfile::set_action_parameter(int argc, char* argv[])//override the functions of the Objet class
{
	//init file action parameter; cmd:cat /cut option:  <FileName> [start] [size] [outfilename]
	this->f_name = (char *)".";//default dir for list/walk/tree/du/glob
	this->s_term.clear();
	this->s_data.clear();
	this->recursive = 0;
	if (argc > 2) this->f_name = argv[2];
	else
	{
		int need_dir = 0;

		if (this->action == (ACTION_T)FileAtcion::list || this->action == (ACTION_T)FileAtcion::dir ||
			this->action == (ACTION_T)FileAtcion::ll || this->action == (ACTION_T)FileAtcion::ls ||
			this->action == (ACTION_T)FileAtcion::walk || this->action == (ACTION_T)FileAtcion::tree ||
			this->action == (ACTION_T)FileAtcion::du || this->action == (ACTION_T)FileAtcion::glob)
			need_dir = 1;
		if (!need_dir)
		{
			this->action_help(file_action, (int)FILE_ACTION_COUNT);
			return -1;
		}
	}
	char * endptr;
	//
	if (this->action == (ACTION_T)FileAtcion::crc)
	{
		if (argc > 3 && 0 != strstr(argv[3], (char*)"crc")) this->crc_func = argv[3]; //check if or not input set crc function 
		else this->crc_func = nullptr;
	}
	//set file command cut parameter
	if (this->action == (ACTION_T)FileAtcion::cut)
	{
		long long value;

		//[start]
		this->s_offset = 0;
		if (argc > 3)
		{
			value=strtoll(argv[3],&endptr,0);
			if(endptr==argv[3]||*endptr!='\0'||value<0)
			{
				printf("Error: start must be a non-negative integer:%s\n",argv[3]);
				return -1;
			}
			this->s_offset=(size_t)value;
		}
		//[size]
		this->s_size = (size_t)-1;
		if (argc > 4)
		{
			value=strtoll(argv[4], &endptr, 0);
			if(endptr==argv[4]||*endptr!='\0'||value< -1)
			{
				printf("Error: size must be an integer >= -1:%s\n",argv[4]);
				return -1;
			}
			this->s_size=(size_t)value;
		}
		//[outfilename]
		if (argc > 5) { this->s_output_fname = argv[5]; }
		else { this->s_output_fname = (char*)CFILE_FILE_OUT; }
	}

	//set file command cat parameter
	if (this->action == (ACTION_T)FileAtcion::cat)
	{
		long long value;

		this->s_offset = 0;
		if (argc > 3)
		{
			value=strtoll(argv[3], &endptr, 0);
			if(endptr==argv[3]||*endptr!='\0'||value<0)
			{
				printf("Error: start must be a non-negative integer:%s\n",argv[3]);
				return -1;
			}
			this->s_offset=(size_t)value;
		}
		//[size]
		this->s_size = (size_t)-1;
		if (argc > 4)
		{
			value=strtoll(argv[4], &endptr, 0);
			if(endptr==argv[4]||*endptr!='\0'||value< -1)
			{
				printf("Error: size must be an integer >= -1:%s\n",argv[4]);
				return -1;
			}
			this->s_size=(size_t)value;
		}
		//[DisplayType={string,hex,hex_offset}
		if (argc > 5) {
			if (0 == strcmp(argv[5], (char*)"string")) this->display_type = DisplayType::string;
			if (0 == strcmp(argv[5], (char*)"hex")) this->display_type = DisplayType::hex;
			if (0 == strcmp(argv[5], (char*)"hex_offset")) this->display_type = DisplayType::hex_offset;
		}
		else {
			this->display_type = DisplayType::string;//default
		}
	}

	//set file commad  copy,rename,move parameter
	if (this->action == (ACTION_T)FileAtcion::copy || this->action == (ACTION_T)FileAtcion::cp ||
		this->action == (ACTION_T)FileAtcion::rename || this->action == (ACTION_T)FileAtcion::rn ||
		this->action == (ACTION_T)FileAtcion::move || this->action == (ACTION_T)FileAtcion::mv
		)
	{
		//[outfilename]
		if (argc > 3) { this->s_output_fname = argv[3]; }
		else { this->s_output_fname = (char*)CFILE_FILE_OUT; }
	}

	//set file commad compare action parameter: "compare   <FileName1> <FileName2>"
	if (this->action == (ACTION_T)FileAtcion::compare || this->action == (ACTION_T)FileAtcion::fc||
		this->action == (ACTION_T)FileAtcion::different || this->action == (ACTION_T)FileAtcion::diff
		)
	{
		if (argc > 3) { //uset out file for right 
			this->fname_left = argv[2];//FileName1
			this->fname_right = argv[3]; //FileName2
			if (argc > 4) { this->diff_file = argv[4]; }//set diff out log file
		}
		else {// input error return 
			this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1;
		}
	}
	
	//command:file.exe find  <dir> <term> 
	if (this->action == (ACTION_T)FileAtcion::find_replace || this->action == (ACTION_T)FileAtcion::fr)
	{
		if (argc > 3) { //uset out file for right 
		}
		else {// input error return 
			this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1;
		}
	}

	//command:file.exe fr   <dir> <term> <find string> <target string>
	if (this->action == (ACTION_T)FileAtcion::find_replace || this->action == (ACTION_T)FileAtcion::fr)
	{
		if (argc > 5) { //uset out file for right 
		}
		else {// input error return 
			this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1;
		}
	}

	//command:file.exe md5 <FileName> [before_print] [after_print]
	if (this->action == (ACTION_T)FileAtcion::md5 )
	{
		if (argc > 3) { //uset before print string
			this->before = argv[3]; //store to before point 
		}

		if (argc > 4) { //uset after print string
			this->after = argv[4];
		}
	}

	//command:file.exe swap   <source_file> <target_file> <start_offset> <size> [out_file]
	if (this->action == (ACTION_T)FileAtcion::swap|| this->action == (ACTION_T)FileAtcion::sw)
	{
		if (argc < 6 ) {
			this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1;
		}

		this->src_file = argv[2];
		this->target_file = argv[3];
		{
			long long value;

			value=strtoll(argv[4], &endptr, 0);
			if(endptr==argv[4]||*endptr!='\0'||value<0)
			{
				printf("Error: start must be a non-negative integer:%s\n",argv[4]);
				return -1;
			}
			this->swap_start=(size_t)value;
			value=strtoll(argv[5], &endptr, 0);
			if(endptr==argv[5]||*endptr!='\0'||value< -1)
			{
				printf("Error: size must be an integer >= -1:%s\n",argv[5]);
				return -1;
			}
			this->swap_size=(size_t)value;
		}
		if (argc > 6) { this->s_output_fname = argv[6]; }
	}

	//command:file.exe list|find <dir> [term]
	if (this->action == (ACTION_T)FileAtcion::list || this->action == (ACTION_T)FileAtcion::dir || \
		this->action == (ACTION_T)FileAtcion::ll || this->action == (ACTION_T)FileAtcion::ls || \
		this->action == (ACTION_T)FileAtcion::find || this->action == (ACTION_T)FileAtcion::fd)
	{
		if (argc > 3) this->s_term = argv[3];
	}

	//command:file.exe write <FileName> <Text> / append <FileName> <Text>
	if (this->action == (ACTION_T)FileAtcion::write || this->action == (ACTION_T)FileAtcion::append)
	{
		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		this->s_data = argv[3];
	}

	//command:file.exe truncate <FileName> <Size>
	if (this->action == (ACTION_T)FileAtcion::truncate)
	{
		char *end=nullptr;
		unsigned long long value;

		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		if (argv[3][0]=='-') { printf("Error: truncate size must not be negative:%s\n",argv[3]); return -1; }
		value=strtoull(argv[3],&end,0);
		if (end==argv[3]||*end!='\0') { printf("Error: truncate size is not a number:%s\n",argv[3]); return -1; }
		if (value>(unsigned long long)0x7FFFFFFFFFFFFFFFULL) { printf("Error: truncate size is too large:%s\n",argv[3]); return -1; }
		this->s_size=(size_t)value;
	}

	//command:file.exe times <Path> [UnixTime]
	if (this->action == (ACTION_T)FileAtcion::times)
	{
		char *end=nullptr;
		long long value;

		this->range_amount.data.l = 0;//0:print only
		this->s_time = 0;
		if (argc > 3)
		{
			if (argv[3][0]=='-') { printf("Error: time must not be negative:%s\n",argv[3]); return -1; }
			value=strtoll(argv[3],&end,0);
			if (end==argv[3]||*end!='\0') { printf("Error: time is not a number:%s\n",argv[3]); return -1; }
			if (value<0||value>253402300799LL) { printf("Error: time out of range 0..253402300799:%s\n",argv[3]); return -1; }
			this->s_time=value;
			this->range_amount.data.l = 1;//1:set time
		}
	}

	//command:file.exe chmod <Path> <Mode>
	if (this->action == (ACTION_T)FileAtcion::chmod)
	{
		char *end=nullptr;
		long value;

		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		value=strtol(argv[3],&end,8);
		if (end==argv[3]||*end!='\0'||value<0||value>07777)
		{
			printf("Error: mode must be octal 0..07777:%s\n",argv[3]);
			return -1;
		}
		this->range_start.data.l = value;
	}

	//command:file.exe head|tail <FileName> [Lines]
	if (this->action == (ACTION_T)FileAtcion::head || this->action == (ACTION_T)FileAtcion::tail)
	{
		char *end=nullptr;
		unsigned long long value;

		this->range_amount.data.ull = 10;//system default lines
		if (argc > 3)
		{
			if (argv[3][0]=='-') { printf("Error: lines must be a non-negative integer:%s\n",argv[3]); return -1; }
			errno=0;
			value=strtoull(argv[3],&end,0);
			if (end==argv[3]||*end!='\0'||errno==ERANGE||value>(unsigned long long)(size_t)-1)
			{
				printf("Error: lines must be a non-negative integer:%s\n",argv[3]);
				return -1;
			}
			this->range_amount.data.ull = value;
		}
	}

	//command:file.exe od <FileName> [Offset] [Length]
	if (this->action == (ACTION_T)FileAtcion::od)
	{
		char *end=nullptr;
		long long value;

		this->s_offset = 0;
		this->s_size = (size_t)-1;//to EOF
		if (argc > 3)
		{
			value=strtoll(argv[3],&end,0);
			if (end==argv[3]||*end!='\0'||value<0)
			{
				printf("Error: offset must be a non-negative integer:%s\n",argv[3]);
				return -1;
			}
			this->s_offset=(size_t)value;
		}
		if (argc > 4)
		{
			value=strtoll(argv[4],&end,0);
			if (end==argv[4]||*end!='\0'||value< -1)
			{
				printf("Error: length must be an integer >= -1:%s\n",argv[4]);
				return -1;
			}
			this->s_size=(size_t)value;//-1 -> (size_t)-1
		}
	}

	//command:file.exe grep <FileName> <Pattern>
	if (this->action == (ACTION_T)FileAtcion::grep)
	{
		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		this->s_data = argv[3];
	}

	//command:file.exe mkdir <DirName> [-p]
	if (this->action == (ACTION_T)FileAtcion::mkdir)
	{
		this->recursive = 0;
		if (argc > 3 && 0 == strcmp(argv[3], (char*)"-p")) this->recursive = 1;
	}

	//command:file.exe glob <DirName> [Pattern]
	if (this->action == (ACTION_T)FileAtcion::glob)
	{
		if (argc > 3) this->s_data = argv[3];
		else this->s_data = "*";//system default: all entries
	}

	//command:file.exe join <DirName> <Name>
	if (this->action == (ACTION_T)FileAtcion::join)
	{
		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		this->s_data = argv[3];
	}

	//command:file.exe verify <FileName> <Hex>
	if (this->action == (ACTION_T)FileAtcion::verify)
	{
		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		this->s_data = argv[3];
	}

	//command:file.exe cmp <FileName1> <FileName2>
	if (this->action == (ACTION_T)FileAtcion::cmp)
	{
		if (argc < 4) { this->action_help(file_action, (int)FILE_ACTION_COUNT); return -1; }
		this->s_output_fname = argv[3];
	}

	return 0;
}

int Cfile::deal_cmd(int argc, char *argv[])
{
	//this->list_cmd(argc, argv);//test ok
	
	//step1.check user input
	if (argc < 2)
	{
		this->action_help(file_action, (int)FILE_ACTION_COUNT);
		return -1;
	}

	//step2.init this->cmd store user input parameter
	this->cmd.argc = argc;//store user input parameter
	this->cmd.argv = argv;

	//step3.get silent cmd
	if (this->get_cmd(argc, argv, (char*)"silent") > 0) this->silent = 1;

	//step4.get action
	this->action = this->get_action(file_action, (int)FILE_ACTION_COUNT, argv[1]);
	if (this->action == 0) this->action = atoll(argv[1]);//no name 
	if (this->action == 0)
	{
		printf("Error:unknown action:%s\n", argv[1]);
		this->action_help(file_action, (int)FILE_ACTION_COUNT);
		return -1;
	}

	//step5.set action parameter
	if(0!=this->set_action_parameter(argc, argv)) return -1;

	//step6.do action 
	this->do_action();

	return 0;
}

#ifndef FILE_TEST
#define FILE_TEST 0//1
#endif

#if FILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	Cfile f;
	int ret;

	f.deal_cmd(argc, argv);
	ret = f.main_return_value;//this->set_main_ret
	if (ret < 0) ret = 1;//process exit code must be 0..255 for cmd/bash
	return ret;
}
#endif
