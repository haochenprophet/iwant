#include "exit.h"
int Cexit::my_init(void *p)
{
	this->name = "Cexit";
	this->alias = "exit";
	return 0;
}

Cexit::Cexit()
{
	this->my_init();
}

Cexit::~Cexit()
{
}

void Cexit::exit_c(int status)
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
