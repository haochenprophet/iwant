#include "iwant_action.h"
int Ciwant_action::my_init(void *p)
{
	this->name = "Ciwant_action";
	this->alias = "iwant_action";
	return 0;
}

Ciwant_action::Ciwant_action()
{
	this->my_init();
}

Ciwant_action::~Ciwant_action()
{

}

#ifndef IWANT_ACTION_TEST
#define IWANT_ACTION_TEST 0//1
#endif

#if IWANT_ACTION_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
