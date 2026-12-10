#include "wscanf.h"
#include <stdarg.h>
#include <wchar.h>

int Cwscanf::my_init(void *p)
{
	this->name = "Cwscanf";
	this->alias = "wscanf";
	return 0;
}

Cwscanf::Cwscanf()
{
	this->my_init();
}

Cwscanf::~Cwscanf()
{

}

int Cwscanf::wscanf_c(const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
	done = vwscanf(format, arg);
	va_end(arg);
	return done;
}

#ifndef WSCANF_TEST
#define WSCANF_TEST 0//1
#endif

#if WSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WSCANF_TEST\n\n";

	return 0;
}
#endif
