#include "funlockfile.h"
#include <stdlib.h>
#if WINDOWS_OS
#include <io.h>
#else
#include <unistd.h>
#include <sys/types.h>
#endif

int Cfunlockfile::my_init(void *p)
{
	this->name = "Cfunlockfile";
	this->alias = "funlockfile";
	return 0;
}

Cfunlockfile::Cfunlockfile()
{
	this->my_init();
}

Cfunlockfile::~Cfunlockfile()
{
}

void Cfunlockfile::funlockfile_c(FILE* stream)
{
#if WINDOWS_OS
	_unlock_file(stream);
#else
	funlockfile(stream);
#endif
}

#ifndef FUNLOCKFILE_TEST
#define FUNLOCKFILE_TEST 0//1
#endif

#if FUNLOCKFILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FUNLOCKFILE_TEST\n\n";
	return 0;
}
#endif
