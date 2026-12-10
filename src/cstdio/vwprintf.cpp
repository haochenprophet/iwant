#include "vwprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cvwprintf::my_init(void *p)
{
	this->name = "Cvwprintf";
	this->alias = "vwprintf";
	return 0;
}

Cvwprintf::Cvwprintf()
{
	this->my_init();
}

Cvwprintf::~Cvwprintf()
{

}

int Cvwprintf::vwprintf_c(const wchar_t* format, va_list arg)
{
	return vwprintf(format, arg);
}

#ifndef VWPRINTF_TEST
#define VWPRINTF_TEST 0//1
#endif

#if VWPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VWPRINTF_TEST\n\n";

	return 0;
}
#endif
