#include "vfwprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cvfwprintf::my_init(void *p)
{
	this->name = "Cvfwprintf";
	this->alias = "vfwprintf";
	return 0;
}

Cvfwprintf::Cvfwprintf()
{
	this->my_init();
}

Cvfwprintf::~Cvfwprintf()
{

}

int Cvfwprintf::vfwprintf_c(FILE* stream, const wchar_t* format, va_list arg)
{
	return vfwprintf(stream, format, arg);
}

#ifndef VFWPRINTF_TEST
#define VFWPRINTF_TEST 0//1
#endif

#if VFWPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VFWPRINTF_TEST\n\n";

	return 0;
}
#endif
