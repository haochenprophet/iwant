#include "ftello.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cftello::my_init(void *p)
{
	this->name = "Cftello";
	this->alias = "ftello";
	return 0;
}

Cftello::Cftello()
{
	this->my_init();
}

Cftello::~Cftello()
{
}

long long Cftello::ftello_c(FILE* stream)
{
#if WINDOWS_OS
	return _ftelli64(stream);
#else
	return (long long)ftello(stream);
#endif
}

#ifndef FTELLO_TEST
#define FTELLO_TEST 0//1
#endif

#if FTELLO_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FTELLO_TEST\n\n";
	return 0;
}
#endif
