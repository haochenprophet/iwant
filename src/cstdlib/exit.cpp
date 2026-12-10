#include "exit.h"
int Cstdlib_exit::my_init(void *p)
{
	this->name = "Cstdlib_exit";
	this->alias = "exit";
	return 0;
}

Cstdlib_exit::Cstdlib_exit()
{
	this->my_init();
}

Cstdlib_exit::~Cstdlib_exit()
{
}

void Cstdlib_exit::exit_c(int status)
{
	exit(status);
}

#ifndef EXIT_TEST
#define EXIT_TEST 0//1
#endif

#if EXIT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "EXIT_TEST\n\n";
	return 0;
}
#endif
