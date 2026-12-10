#include "asprintf.h"
#include <stdarg.h>
#include <stdlib.h>

int Casprintf::my_init(void *p)
{
	this->name = "Casprintf";
	this->alias = "asprintf";
	return 0;
}

Casprintf::Casprintf()
{
	this->my_init();
}

Casprintf::~Casprintf()
{

}

int Casprintf::asprintf_c(char** strp, const char* format, ...)
{
	va_list arg;
	int needed;
	char* out;

	if (strp == nullptr || format == nullptr) return -1;
	va_start(arg, format);
	needed = vsnprintf(nullptr, 0, format, arg);
	va_end(arg);
	if (needed < 0) { *strp = nullptr; return -1; }
	out = (char*)malloc((size_t)needed + 1);
	if (out == nullptr) { *strp = nullptr; return -1; }
	va_start(arg, format);
	vsnprintf(out, (size_t)needed + 1, format, arg);
	va_end(arg);
	*strp = out;
	return needed;
}

#ifndef ASPRINTF_TEST
#define ASPRINTF_TEST 0//1
#endif

#if ASPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "ASPRINTF_TEST\n\n";

	return 0;
}
#endif
