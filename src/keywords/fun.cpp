#include "fun.h"
int Cfun::my_init(void *p)
{
	this->name = "Cfun";
	this->alias = "fun";
	return 0;
}

Cfun::Cfun()
{
	this->my_init();
}

int Cfun::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
