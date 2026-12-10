#include "iwant_memory.h"
int Ciwant_memory::my_init(void *p)
{
	this->name = "Ciwant_memory";
	this->alias = "iwant_memory";
	return 0;
}

Ciwant_memory::Ciwant_memory()
{
	this->my_init();
}

Ciwant_memory::~Ciwant_memory()
{

}

#ifndef IWANT_MEMORY_TEST
#define IWANT_MEMORY_TEST 0//1
#endif

#if IWANT_MEMORY_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
