#include "vasprintf.h"
#include <stdarg.h>
#include <stdlib.h>

int Cvasprintf::my_init(void *p)
{
	this->name = "Cvasprintf";
	this->alias = "vasprintf";
	return 0;
}

Cvasprintf::Cvasprintf()
{
	this->my_init();
}

Cvasprintf::~Cvasprintf()
{

}

int Cvasprintf::vasprintf_c(char** strp, const char* format, va_list arg)
{
	va_list copy;
	int needed;
	char* out;

	if (strp == nullptr || format == nullptr) return -1;
	va_copy(copy, arg);
	needed = vsnprintf(nullptr, 0, format, copy);
	va_end(copy);
	if (needed < 0) { *strp = nullptr; return -1; }
	out = (char*)malloc((size_t)needed + 1);
	if (out == nullptr) { *strp = nullptr; return -1; }
	vsnprintf(out, (size_t)needed + 1, format, arg);
	*strp = out;
	return needed;
}

#ifndef VASPRINTF_TEST
#define VASPRINTF_TEST 0//1
#endif

#if VASPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VASPRINTF_TEST\n\n";

	return 0;
}
#endif
