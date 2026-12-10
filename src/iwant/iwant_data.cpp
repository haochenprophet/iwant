#include "iwant_data.h"
int Ciwant_data::my_init(void *p)
{
	this->name = "Ciwant_data";
	this->alias = "iwant_data";
	return 0;
}

Ciwant_data::Ciwant_data()
{
	this->my_init();
}

Ciwant_data::~Ciwant_data()
{

}

#ifndef IWANT_DATA_TEST
#define IWANT_DATA_TEST 0//1
#endif

#if IWANT_DATA_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
