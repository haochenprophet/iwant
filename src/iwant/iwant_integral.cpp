#include "iwant_integral.h"
int Ciwant_integral::my_init(void *p)
{
	this->name = "Ciwant_integral";
	this->alias = "iwant_integral";
	return 0;
}

Ciwant_integral::Ciwant_integral()
{
	this->my_init();
}

Ciwant_integral::~Ciwant_integral()
{

}

#ifndef IWANT_INTEGRAL_TEST
#define IWANT_INTEGRAL_TEST 0//1
#endif

#if IWANT_INTEGRAL_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
