#include "iwant_algorithm.h"
int Ciwant_algorithm::my_init(void *p)
{
	this->name = "Ciwant_algorithm";
	this->alias = "iwant_algorithm";
	return 0;
}

Ciwant_algorithm::Ciwant_algorithm()
{
	this->my_init();
}

Ciwant_algorithm::~Ciwant_algorithm()
{

}

#ifndef IWANT_ALGORITHM_TEST
#define IWANT_ALGORITHM_TEST 0//1
#endif

#if IWANT_ALGORITHM_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
