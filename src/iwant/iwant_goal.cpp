#include "iwant_goal.h"
int Ciwant_goal::my_init(void *p)
{
	this->name = "Ciwant_goal";
	this->alias = "iwant_goal";
	return 0;
}

Ciwant_goal::Ciwant_goal()
{
	this->my_init();
}

Ciwant_goal::~Ciwant_goal()
{

}

#ifndef IWANT_GOAL_TEST
#define IWANT_GOAL_TEST 0//1
#endif

#if IWANT_GOAL_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
