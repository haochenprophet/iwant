#include "iwant_verify.h"
int Ciwant_verify::my_init(void *p)
{
	this->name = "Ciwant_verify";
	this->alias = "iwant_verify";
	return 0;
}

Ciwant_verify::Ciwant_verify()
{
	this->my_init();
}

Ciwant_verify::~Ciwant_verify()
{

}

#ifndef IWANT_VERIFY_TEST
#define IWANT_VERIFY_TEST 0//1
#endif

#if IWANT_VERIFY_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
