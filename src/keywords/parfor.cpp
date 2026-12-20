#include "parfor.h"
int Cparfor::my_init(void *p)
{
	this->name = "Cparfor";
	this->alias = "parfor";
	return 0;
}

Cparfor::Cparfor()
{
	this->my_init();
}

int Cparfor::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
