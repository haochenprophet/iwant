// Minimal Object stub for ai/iwant-class/validation (generated package).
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
using std::wstring;
using std::endl;

// Udata/u_data compatibility mirror of src/data/data.h (fields/enum only; the
// validation stub does not implement Udata methods). Tree payload code uses
// these fields to bridge Udata values without linking src/data/data.cpp.
typedef struct data_buffer_struct
{
	void *start;
	void *end;
} data_buffer;

enum class UdataType
{
	none = 0,
	bool_b,
	char_c,
	unsigned_char_uc,
	wchart_wc,
	short_s,
	unsigned_short_us,
	int_i,
	unsigned_int_ui,
	long_l,
	unsigned_long_ul,
	long_long_ll,
	unsigned_long_long_ull,
	float_f,
	double_d,
	void_p,
	char_cp,
	unsigned_char_ucp,
	wchart_wcp,
	short_sp,
	unsigned_short_usp,
	int_ip,
	unsigned_int_uip,
	long_lp,
	unsigned_long_ulp,
	long_long_llp,
	unsigned_long_long_ullp,
	float_fp,
	double_dp,
	std_string_ss,
	std_wstring_sws,
	buffer
};

typedef union union_data
{
	bool b;
	char c;
	unsigned char uc;
	wchar_t wc;
	short s;
	unsigned short us;
	int i;
	unsigned int ui;
	long l;
	unsigned long ul;
	long long ll;
	unsigned long long ull;
	float f;
	double d;
	void *p;
	char *cp;
	unsigned char *ucp;
	wchar_t *wcp;
	short *sp;
	unsigned short *usp;
	int *ip;
	unsigned int *uip;
	long *lp;
	unsigned long *ulp;
	long long *llp;
	unsigned long long *ullp;
	float *fp;
	double *dp;
	std::string *ss;
	std::wstring *sws;
	void *data;
	data_buffer buffer;
} u_data;

class Udata
{
public:
	UdataType type;
	u_data data;
	size_t len;
public:
	Udata() { this->data.ull = 0; this->type = UdataType::none; this->len = 1; }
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
		void addMe(Object *o=nullptr);
		virtual Object *where();
		// File-package compatibility: Cfile re-exports these base members.
		long my_id();
		int64_t copy(uint8_t* source, uint8_t* dest, int64_t size);
		int64_t copy(uint8_t* source, uint8_t* dest, uint8_t* source_end);
		int different(void* p = nullptr);
	};
}

using namespace n_object;

#ifndef REGISTER_OBJECT_CLASS
#define REGISTER_OBJECT_CLASS(cls)
#endif

#endif
