#include "action.h"

REGISTER_OBJECT_CLASS(Caction)//Round 004: make Caction constructible by name
int Caction::my_init(void *p)
{
	this->name = "Caction";
	this->alias = "action";
	return 0;
}

Caction::Caction()
{
	this->my_init();
}
