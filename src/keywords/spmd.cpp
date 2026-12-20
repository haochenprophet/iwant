#include "spmd.h"
int Cspmd::my_init(void *p)
{
	this->name = "Cspmd";
	this->alias = "spmd";
	return 0;
}

Cspmd::Cspmd()
{
	this->my_init();
}

int Cspmd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
