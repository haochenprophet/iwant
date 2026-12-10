#include "iwant_time.h"
int Ciwant_time::my_init(void *p)
{
	this->name = "Ciwant_time";
	this->alias = "iwant_time";
	return 0;
}

Ciwant_time::Ciwant_time()
{
	this->my_init();
}

Ciwant_time::~Ciwant_time()
{

}

#ifndef IWANT_TIME_TEST
#define IWANT_TIME_TEST 0//1
#endif

#if IWANT_TIME_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
