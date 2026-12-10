#include "vswprintf.h"
#include <stdarg.h>
#include <wchar.h>

int Cvswprintf::my_init(void *p)
{
	this->name = "Cvswprintf";
	this->alias = "vswprintf";
	return 0;
}

Cvswprintf::Cvswprintf()
{
	this->my_init();
}

Cvswprintf::~Cvswprintf()
{

}

int Cvswprintf::vswprintf_c(wchar_t* s, size_t n, const wchar_t* format, va_list arg)
{
	return vswprintf(s, n, format, arg);
}

#ifndef VSWPRINTF_TEST
#define VSWPRINTF_TEST 0//1
#endif

#if VSWPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VSWPRINTF_TEST\n\n";

	return 0;
}
#endif
