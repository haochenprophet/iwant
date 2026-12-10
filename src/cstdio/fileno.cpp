#include "fileno.h"
#include <stdarg.h>


int Cfileno::my_init(void *p)
{
	this->name = "Cfileno";
	this->alias = "fileno";
	return 0;
}

Cfileno::Cfileno()
{
	this->my_init();
}

Cfileno::~Cfileno()
{

}

int Cfileno::fileno_c(FILE* stream)
{
#if WINDOWS_OS
	return _fileno(stream);
#else
	return fileno(stream);
#endif
}

#ifndef FILENO_TEST
#define FILENO_TEST 0//1
#endif

#if FILENO_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FILENO_TEST\n\n";

	return 0;
}
#endif
