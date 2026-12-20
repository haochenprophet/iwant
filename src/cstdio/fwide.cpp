#include "fwide.h"
#include <stdarg.h>
#include <wchar.h>

int Cfwide::my_init(void *p)
{
	this->name = "Cfwide";
	this->alias = "fwide";
	return 0;
}

Cfwide::Cfwide()
{
	this->my_init();
}

Cfwide::~Cfwide()
{

}

int Cfwide::fwide_c(FILE* stream, int mode)
{
#if WINDOWS_OS
	//MSVCRT leaves fwide() unimplemented; mirror its stub contract without depending on the symbol
	(void)stream;
	return mode;
#else
	return fwide(stream, mode);
#endif
}

#ifndef FWIDE_TEST
#define FWIDE_TEST 0//1
#endif

#if FWIDE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FWIDE_TEST\n\n";

	return 0;
}
#endif
