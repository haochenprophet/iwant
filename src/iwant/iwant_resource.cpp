#include "iwant_resource.h"
int Ciwant_resource::my_init(void *p)
{
	this->name = "Ciwant_resource";
	this->alias = "iwant_resource";
	return 0;
}

Ciwant_resource::Ciwant_resource()
{
	this->my_init();
}

Ciwant_resource::~Ciwant_resource()
{

}

#ifndef IWANT_RESOURCE_TEST
#define IWANT_RESOURCE_TEST 0//1
#endif

#if IWANT_RESOURCE_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
