#include "trap.h"
int Ctrap::my_init(void *p)
{
	this->name = "Ctrap";
	this->alias = "trap";
	return 0;
}

Ctrap::Ctrap()
{
	this->my_init();
}

int Ctrap::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
