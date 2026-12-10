#include "flockfile.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cflockfile::my_init(void *p)
{
	this->name = "Cflockfile";
	this->alias = "flockfile";
	return 0;
}

Cflockfile::Cflockfile()
{
	this->my_init();
}

Cflockfile::~Cflockfile()
{
}

void Cflockfile::flockfile_c(FILE* stream)
{
#if WINDOWS_OS
	_lock_file(stream);
#else
	flockfile(stream);
#endif
}

#ifndef FLOCKFILE_TEST
#define FLOCKFILE_TEST 0//1
#endif

#if FLOCKFILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FLOCKFILE_TEST\n\n";
	return 0;
}
#endif
