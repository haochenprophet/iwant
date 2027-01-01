#include "stdout.h"
int Cstdout::my_init(void *p)
{
	this->name = "Cstdout";
	this->alias = "stdout";
	return 0;
}

Cstdout::Cstdout()
{
	this->my_init();
}

FILE* Cstdout::stdout_c(void)
{
	return stdout;
}

Cstdout::~Cstdout()
{

}

#ifndef STDOUT_TEST
#define STDOUT_TEST 0//1
#endif

#if STDOUT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
