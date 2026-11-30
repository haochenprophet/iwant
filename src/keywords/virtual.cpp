#include "virtual.h"
int Cvirtual::my_init(void *p)
{
	this->name = "Cvirtual";
	this->alias = "virtual";
	return 0;
}

Cvirtual::Cvirtual()
{
	this->my_init();
}

int Cvirtual::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
