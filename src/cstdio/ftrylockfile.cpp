#include "ftrylockfile.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cftrylockfile::my_init(void *p)
{
	this->name = "Cftrylockfile";
	this->alias = "ftrylockfile";
	return 0;
}

Cftrylockfile::Cftrylockfile()
{
	this->my_init();
}

Cftrylockfile::~Cftrylockfile()
{
}

int Cftrylockfile::ftrylockfile_c(FILE* stream)
{
#if WINDOWS_OS
	_lock_file(stream);
	return 0;
#else
	return ftrylockfile(stream);
#endif
}

#ifndef FTRYLOCKFILE_TEST
#define FTRYLOCKFILE_TEST 0//1
#endif

#if FTRYLOCKFILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FTRYLOCKFILE_TEST\n\n";
	return 0;
}
#endif
