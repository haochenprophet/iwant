#include "wprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cwprintf::my_init(void *p)
{
	this->name = "Cwprintf";
	this->alias = "wprintf";
	return 0;
}

Cwprintf::Cwprintf()
{
	this->my_init();
}

Cwprintf::~Cwprintf()
{

}

int Cwprintf::wprintf_c(const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
	done = vwprintf(format, arg);
	va_end(arg);
	return done;
}

#ifndef WPRINTF_TEST
#define WPRINTF_TEST 0//1
#endif

#if WPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WPRINTF_TEST\n\n";

	return 0;
}
#endif
