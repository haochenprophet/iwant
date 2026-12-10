#include "iwant_function.h"
int Ciwant_function::my_init(void *p)
{
	this->name = "Ciwant_function";
	this->alias = "iwant_function";
	return 0;
}

Ciwant_function::Ciwant_function()
{
	this->my_init();
}

Ciwant_function::~Ciwant_function()
{

}

#ifndef IWANT_FUNCTION_TEST
#define IWANT_FUNCTION_TEST 0//1
#endif

#if IWANT_FUNCTION_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
