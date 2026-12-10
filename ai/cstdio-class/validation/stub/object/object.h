// Minimal Object stub for ai/cstdio-class/validation.
// Links the real src/cstdio translation units without the full iwant framework.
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
#include "object/object_expr.h"

using std::string;
using std::wstring;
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
		string s_url;
		wstring ws_url;
		wstring ws_term;
		int silent;
		int error;
		int main_return_value;
		ACTION_T action;
		Ccmd cmd;
		void *before;
		void *after;
		Udata range_start;
		Udata range_amount;
		std::list<void *> family;
	public:
		Object();
		virtual ~Object();
		virtual int my_init(void *p=nullptr);
		virtual size_t my_size();
		virtual int func(void *p=nullptr);
		virtual int get(void *p=nullptr);
		virtual int set_action_parameter(int argc, char* argv[]);
		virtual int do_action(void *a=nullptr);
		virtual int deal_cmd(int argc, char *argv[]);
		virtual int execute(void *p = nullptr);
		virtual int display(void *p = nullptr);
		int allot(int size, void **o_addr);
		int delete_allot(void **addr);
		wstring s_ws(string *sp);
		string ws_s(wstring *ws);
		wstring wc_s(wchar_t *wc);
		int set_main_ret(int ret);
		int action_help(Action *a, int count);
		ACTION_T get_action(Action *a, int count, char *name);
		int get_cmd(int argc, char *argv[], char *cmd);
		// cstdio package registration hooks
		void addMe(Object *o=nullptr);
		int parse_call_expression(const std::string &text, Cexpr_node &out,
			std::string *error = nullptr) const;
		int eval_call_expression(const std::string &text, Cexpr_result &result,
			const std::vector<Cexpr_value> &positional = std::vector<Cexpr_value>());
		virtual bool can_call_expression(const std::string &alias,
			const std::vector<Cexpr_value> &args) const;
		virtual int invoke_call_expression(const std::string &alias,
			const std::vector<Cexpr_value> &args, Cexpr_result &result);
		virtual Object *where();
	};
}

using namespace n_object;

#ifndef REGISTER_OBJECT_CLASS
#define REGISTER_OBJECT_CLASS(cls)
#endif

#endif
