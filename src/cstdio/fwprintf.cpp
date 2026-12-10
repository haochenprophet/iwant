#include "fwprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cfwprintf::my_init(void *p)
{
	this->name = "Cfwprintf";
	this->alias = "fwprintf";
	return 0;
}

Cfwprintf::Cfwprintf()
{
	this->my_init();
}

Cfwprintf::~Cfwprintf()
{

}

int Cfwprintf::fwprintf_c(FILE* stream, const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
	done = vfwprintf(stream, format, arg);
	va_end(arg);
	return done;
}

#ifndef FWPRINTF_TEST
#define FWPRINTF_TEST 0//1
#endif

#if FWPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FWPRINTF_TEST\n\n";

	return 0;
}
#endif
