#include "swprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cswprintf::my_init(void *p)
{
	this->name = "Cswprintf";
	this->alias = "swprintf";
	return 0;
}

Cswprintf::Cswprintf()
{
	this->my_init();
}

Cswprintf::~Cswprintf()
{

}

int Cswprintf::swprintf_c(wchar_t* s, size_t n, const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
	done = vswprintf(s, n, format, arg);
	va_end(arg);
	return done;
}

#ifndef SWPRINTF_TEST
#define SWPRINTF_TEST 0//1
#endif

#if SWPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "SWPRINTF_TEST\n\n";

	return 0;
}
#endif
