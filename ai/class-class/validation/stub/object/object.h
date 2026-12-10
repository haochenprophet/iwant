// 仅用于编译/行为验证的最小 Object 桩：不是产品代码，不进入 src/。
#ifndef OBJECT_H
#define OBJECT_H

#include <iostream>
#include <fstream>
#include <string>
#include <list>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>

#include "action/action_type.h"

using std::string;
using std::endl;

union Udata
{
	struct { long l; } data;
	unsigned long long ull;
};

class Ccmd
{
public:
	int argc;
	char **argv;
public:
	Ccmd() { argc = 0; argv = nullptr; }
};

namespace n_object {

	class Object
	{
	public:
		string name;
		string alias;
		string s_term;
		string syntax;
		string temp;
		string cpp_temp;
		string s_tag;
		string s_rep;
		int silent;
		int error;
		int main_return_value;
		ACTION_T action;
		Ccmd cmd;
		void s_toupper(string &str);
		int s_replace(string *base,string *tag,string *rep);
		int toupper_replace(string *base,string *tag,string *rep);
		int replace_temp(int upper_s=0);
		int tag_temp(char *tag_value,int upper_s=1);
		bool is_identifier(char *str,void ** o_addr =nullptr);
		bool is_path(char *str,void ** o_addr=nullptr);
		bool is_definable(char *s);
		void *before;
		void *after;
		Udata range_start;
		Udata range_amount;
	public:
		Object();
		virtual ~Object();
		virtual int my_init(void *p=nullptr);
		virtual int set_action_parameter(int argc, char* argv[]);
		virtual int do_action(void *a=nullptr);
		virtual int deal_cmd(int argc, char *argv[]);
		long my_id();
		int set_main_ret(int ret);
		int action_help(Action *a, int count);
		ACTION_T get_action(Action *a, int count, char *name);
		int get_cmd(int argc, char *argv[], char *cmd);
		// Members that Cfile re-exports with `using Object::...`.
		// They stay non-virtual here: the stub does not link src/object.
		int64_t copy(uint8_t* source, uint8_t* dest, int64_t size);
		int64_t copy(uint8_t* source, uint8_t* dest, uint8_t* source_end);
		int different(void* p = nullptr);
	};
}

using namespace n_object;

// The real object_def.h registers every class for Object::create_by_name();
// the validation build has no object factory, so the macro expands to nothing.
#ifndef REGISTER_OBJECT_CLASS
#define REGISTER_OBJECT_CLASS(cls)
#endif

#endif
