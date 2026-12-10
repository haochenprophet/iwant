#include "dprintf.h"
#include "vdprintf.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cdprintf::my_init(void *p)
{
	this->name = "Cdprintf";
	this->alias = "dprintf";
	return 0;
}

Cdprintf::Cdprintf()
{
	this->my_init();
}

Cdprintf::~Cdprintf()
{
}

int Cdprintf::dprintf_c(int fd, const char* format, ...)
{
	va_list ap;
	int rc;

	va_start(ap, format);
	rc = Cvdprintf::vdprintf_c(fd, format, ap);
	va_end(ap);
	return rc;
}

#ifndef DPRINTF_TEST
#define DPRINTF_TEST 0//1
#endif

#if DPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "DPRINTF_TEST\n\n";
	return 0;
}
#endif
