#include "fseeko.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cfseeko::my_init(void *p)
{
	this->name = "Cfseeko";
	this->alias = "fseeko";
	return 0;
}

Cfseeko::Cfseeko()
{
	this->my_init();
}

Cfseeko::~Cfseeko()
{
}

int Cfseeko::fseeko_c(FILE* stream, long long offset, int whence)
{
#if WINDOWS_OS
	return _fseeki64(stream, offset, whence);
#else
	return fseeko(stream, (off_t)offset, whence);
#endif
}

#ifndef FSEEKO_TEST
#define FSEEKO_TEST 0//1
#endif

#if FSEEKO_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FSEEKO_TEST\n\n";
	return 0;
}
#endif
