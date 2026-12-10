#include "fwscanf.h"
#include <stdarg.h>
#include <wchar.h>

int Cfwscanf::my_init(void *p)
{
	this->name = "Cfwscanf";
	this->alias = "fwscanf";
	return 0;
}

Cfwscanf::Cfwscanf()
{
	this->my_init();
}

Cfwscanf::~Cfwscanf()
{

}

int Cfwscanf::fwscanf_c(FILE* stream, const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
	done = vfwscanf(stream, format, arg);
	va_end(arg);
	return done;
}

#ifndef FWSCANF_TEST
#define FWSCANF_TEST 0//1
#endif

#if FWSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FWSCANF_TEST\n\n";

	return 0;
}
#endif
