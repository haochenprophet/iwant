#include "iwant_task.h"
int Ciwant_task::my_init(void *p)
{
	this->name = "Ciwant_task";
	this->alias = "iwant_task";
	return 0;
}

Ciwant_task::Ciwant_task()
{
	this->my_init();
}

Ciwant_task::~Ciwant_task()
{

}

#ifndef IWANT_TASK_TEST
#define IWANT_TASK_TEST 0//1
#endif

#if IWANT_TASK_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
