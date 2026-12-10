#include "vdprintf.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cvdprintf::my_init(void *p)
{
	this->name = "Cvdprintf";
	this->alias = "vdprintf";
	return 0;
}

Cvdprintf::Cvdprintf()
{
	this->my_init();
}

Cvdprintf::~Cvdprintf()
{
}

int Cvdprintf::vdprintf_c(int fd, const char* format, va_list ap)
{
	va_list copy;
	int needed;
	char* buffer;
	int written;

	va_copy(copy, ap);
	needed = vsnprintf(nullptr, 0, format, copy);
	va_end(copy);
	if (needed < 0) return needed;
	buffer = (char*)malloc((size_t)needed + 1);
	if (buffer == nullptr) return -1;
	vsnprintf(buffer, (size_t)needed + 1, format, ap);
#if WINDOWS_OS
	written = _write(fd, buffer, (unsigned int)needed);
#else
	written = (int)write(fd, buffer, (size_t)needed);
#endif
	free(buffer);
	return written == needed ? needed : -1;
}

#ifndef VDPRINTF_TEST
#define VDPRINTF_TEST 0//1
#endif

#if VDPRINTF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VDPRINTF_TEST\n\n";
	return 0;
}
#endif
