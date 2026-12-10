#include "fdopen.h"
#include <stdarg.h>


int Cfdopen::my_init(void *p)
{
	this->name = "Cfdopen";
	this->alias = "fdopen";
	return 0;
}

Cfdopen::Cfdopen()
{
	this->my_init();
}

Cfdopen::~Cfdopen()
{

}

FILE* Cfdopen::fdopen_c(int fd, const char* mode)
{
#if WINDOWS_OS
	return _fdopen(fd, mode);
#else
	return fdopen(fd, mode);
#endif
}

#ifndef FDOPEN_TEST
#define FDOPEN_TEST 0//1
#endif

#if FDOPEN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FDOPEN_TEST\n\n";

	return 0;
}
#endif
