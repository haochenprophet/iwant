// 桩实现：只用于让 src/file 与新增 worker 在无完整框架时编译并做 CLI 行为验证。
#include "object/object.h"
#include "output/display.h"
#include "algorithm/replace.h"
#include "algorithm/insert.h"
#include "math/crc.h"
#include "math/md5.h"
#include "path/path.h"
#include "text/text_line.h"

static long g_object_id=0;

Object::Object()
{
	this->name="Object";
	this->alias="object";
	this->silent=0;
	this->error=0;
	this->main_return_value=-1;
	this->action=0;
	this->before=nullptr;
	this->after=nullptr;
	this->range_start.data.ull=0;
	this->range_amount.data.ull=0;
	this->my_id();
}

Object::~Object()
{
}

long Object::my_id()
{
	return ++g_object_id;
}

int Object::my_init(void *p)
{
	return 0;
}

int Object::set_action_parameter(int argc, char* argv[])
{
	return 0;
}

int Object::do_action(void *a)
{
	return 0;
}

int Object::deal_cmd(int argc, char *argv[])
{
	return -1;
}

int Object::set_main_ret(int ret)
{
	this->main_return_value=ret;
	return ret;
}

static int is_action_end(Action *a)
{
	if(a->t==0&&a->action_class==0&&a->name==nullptr) return 1;
	return 0;
}

int Object::action_help(Action *a, int count)
{
	int i;

	printf("[action]:\n");
	for(i=0;i<count;i++)
	{
		if(is_action_end(&a[i])) break;
		if(a[i].name) printf("%d %s",(int)a[i].t,a[i].name);
		if(a[i].help) printf(" :%s ",a[i].help);
		printf("\n");
	}
	return 0;
}

ACTION_T Object::get_action(Action *a, int count, char *name)
{
	int i;

	for(i=0;i<count;i++)
	{
		if(is_action_end(&a[i])) break;
		if(a[i].name&&0==strcmp(a[i].name,name)) return a[i].t;
	}
	return (ACTION_T)0;
}

int Object::get_cmd(int argc, char *argv[], char *cmd)
{
	while(argc>0)
	{
		argc--;
		if(0==strcmp(argv[argc],cmd)) return argc;
	}
	return -1;
}

Cdisplay::Cdisplay()
{
	this->name="Cdisplay";
	this->alias="display";
}

int Cdisplay::my_init(void *p)
{
	return 0;
}

int Cdisplay::display(uint8_t * start, uint8_t * end, DisplayType t)
{
	uint8_t *p;

	if(!start||!end) return -1;
	for(p=start;p<end;p++)
	{
		if(t==DisplayType::string) putchar(*p);
		else printf("%02X ",*p);
	}
	return 0;
}

Creplace::Creplace()
{
	this->name="Creplace";
	this->alias="replace";
}

int Creplace::replace(char* inputfile, char* outputfile, char* find_str, char* replace_str,
	uint8_t* end_find_data, size_t end_find_size)
{
	printf("stub:Creplace::replace(%s,%s,%s,%s)\n",inputfile?inputfile:"",outputfile?outputfile:"",
		find_str?find_str:"",replace_str?replace_str:"");
	return 0;
}

int Creplace::replace(wchar_t* inputfile, wchar_t* outputfile, char* find_str, char* replace_str,
	uint8_t* end_find_data, size_t end_find_size)
{
	printf("stub:Creplace::replace(wide)\n");
	return 0;
}

int Creplace::replace(int argc, char* argv[])
{
	printf("stub:Creplace::replace(argc=%d)\n",argc);
	return 0;
}

Cinsert::Cinsert()
{
	this->name="Cinsert";
	this->alias="insert";
}

int Cinsert::insert(int argc, char* argv[])
{
	printf("stub:Cinsert::insert(argc=%d)\n",argc);
	return 0;
}

int Ccrc::execute(char* fun_name, uint8_t* data, size_t length, uint32_t* crc)
{
	uint32_t sum=0;
	size_t i;

	for(i=0;i<length;i++) sum=(sum*31u)+data[i];
	if(crc) *crc=sum;
	printf("stub:Ccrc::execute(%s,len=%llu)\n",fun_name?fun_name:"",(unsigned long long)length);
	return 0;
}

int Cmd5::file(char* filename)
{
	printf("stub:Cmd5::file(%s)\n",filename?filename:"");
	return 0;
}

void Cmd5::display(bool cr_lf)
{
	printf("stub:Cmd5::display\n");
}

int Cpath::list(char* dir_name, char* term, int display, int to_list, int recursive)
{
	printf("stub:Cpath::list(%s,%s)\n",dir_name?dir_name:"",term?term:"");
	return 0;
}

int Cpath::display()
{
	return 0;
}

int Cpath::display(void *p)
{
	return 0;
}

int Cpath::execute(Object *o)
{
	return 0;
}

size_t Ctext_line::split_line(char* start, char* end)
{
	return 0;
}

int Ctext_line::diff(Ctext_line * text_line, char * out_file)
{
	printf("stub:Ctext_line::diff(%s)\n",out_file?out_file:"");
	return 0;
}

// ---- shared validation-stub Object surface (tree package + file re-exports) ----
size_t Object::my_size()
{
	return sizeof(Object);
}

int Object::func(void *p)
{
	return 0;
}

int Object::get(void *p)
{
	return 0;
}

int Object::execute(void *p)
{
	return 0;
}

int Object::display(void *p)
{
	return 0;
}

int Object::allot(int size, void **o_addr)
{
	if(o_addr==nullptr||size<=0) return 0;
	*o_addr=new char[(size_t)size];
	return size;
}

int Object::delete_allot(void **addr)
{
	if(addr!=nullptr&&*addr!=nullptr)
	{
		delete[] (char *)(*addr);
		*addr=nullptr;
	}
	return 0;
}

wstring Object::s_ws(string *sp)
{
	wstring out;

	if(sp==nullptr) return out;
	out.assign(sp->begin(),sp->end());
	return out;
}

string Object::ws_s(wstring *ws)
{
	string out;

	if(ws==nullptr) return out;
	out.assign(ws->begin(),ws->end());
	return out;
}

wstring Object::wc_s(wchar_t *wc)
{
	return wstring(wc?wc:L"");
}

void Object::addMe(Object *o)
{
	(void)o;
}

Object * Object::where()
{
	return this;
}

int64_t Object::copy(uint8_t* source, uint8_t* dest, int64_t size)
{
	if(source==nullptr||dest==nullptr||size<0) return -1;
	if(size>0) memcpy(dest,source,(size_t)size);
	return size;
}

int64_t Object::copy(uint8_t* source, uint8_t* dest, uint8_t* source_end)
{
	if(source==nullptr||dest==nullptr||source_end==nullptr||source_end<source) return -1;
	return Object::copy(source,dest,(int64_t)(source_end-source));
}

int Object::different(void *p)
{
	(void)p;
	return 0;
}
