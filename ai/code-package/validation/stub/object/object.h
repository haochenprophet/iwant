// Harness-only minimal Object stub for validation builds; not product code, not under src/.
#ifndef OBJECT_H
#define OBJECT_H

// harness-only no-op: real framework registers classes in src/object/object_def.h
#ifndef REGISTER_OBJECT_CLASS
#define REGISTER_OBJECT_CLASS(cls) static int cls##_stub_registered_ __attribute__((unused)) = 0;
#endif

#include <iostream>
#include <fstream>
#include <string>
#include <list>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <ctype.h>

#include "action/action_type.h"
#include "syntax/syntax_def.h"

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

class Cparameter
{
public:
	void *in;
	void *out;
	int size_in;
	int size_out;
public:
	Cparameter() { in = nullptr; out = nullptr; size_in = 0; size_out = 0; }
};

namespace n_object {

	class Object
	{
	public:
		string name;
		string alias;
		string package;
		string upper_str;
		string temp;
		string syntax;
		string s_tag;
		string s_term;
		int silent;
		int error;
		int main_return_value;
		ACTION_T action;
		Ccmd cmd;
		void *before;
		void *after;
		Udata range_start;
		Udata range_amount;
	public:
		Object();
		virtual ~Object();
		virtual int my_init(void *p=nullptr);
		virtual size_t my_size();
		virtual int func(void *p=nullptr);
		virtual int get(void *p=nullptr);
		int execute() { return 0; }//base overload used by Ckeyword::using Object::execute
		int copy(Object *o) { (void)o; return 0; }//base overloads used by file workers
		int different(Object *o) { (void)o; return 0; }
		virtual int set_action_parameter(int argc, char* argv[]);
		virtual int do_action(void *a=nullptr);
		virtual int deal_cmd(int argc, char *argv[]);
		long my_id();
		int set_main_ret(int ret);
		int action_help(Action *a, int count);
		ACTION_T get_action(Action *a, int count, char *name);
		int get_cmd(int argc, char *argv[], char *cmd);
		int allot(int size = 4096, void *buf_owner = nullptr);
		int delete_allot(void **addr);
		int delete_allot(void *buf_owner = nullptr);
		void set_upper_str(string &s);
		int s_replace(string *base, string *tag, string *rep);
		int s_replace(string *base, char *tag, char *rep);
		int s_replace(string *base);
		int list_cmd(int argc, char *argv[]);
	};

}

using namespace n_object;

#endif
