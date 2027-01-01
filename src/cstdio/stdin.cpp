#include "stdin.h"
int Cstdin::my_init(void *p)
{
	this->name = "Cstdin";
	this->alias = "stdin";
	return 0;
}

Cstdin::Cstdin()
{
	this->my_init();
}

FILE* Cstdin::stdin_c(void)
{
	return stdin;
}

Cstdin::~Cstdin()
{

}

#ifndef STDIN_TEST
#define STDIN_TEST 0//1
#endif

#if STDIN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
