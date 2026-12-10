#include "iwant_space.h"
int Ciwant_space::my_init(void *p)
{
	this->name = "Ciwant_space";
	this->alias = "iwant_space";
	return 0;
}

Ciwant_space::Ciwant_space()
{
	this->my_init();
}

Ciwant_space::~Ciwant_space()
{

}

#ifndef IWANT_SPACE_TEST
#define IWANT_SPACE_TEST 0//1
#endif

#if IWANT_SPACE_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
