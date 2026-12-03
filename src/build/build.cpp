#include "build.h"
#include "build_action.i"

REGISTER_OBJECT_CLASS(Cbuild)//Round 024: constructible by name

int Cbuild::my_init(void *p)
{
	this->name = "Cbuild";
	this->alias = "build";
	return 0;
}

Cbuild::Cbuild()
{
	this->my_init();
}
