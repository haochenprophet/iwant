#include "price.h"
int Cprice::my_init(void *p)
{
	this->name = "Cprice";
	this->alias = "price";
	return 0;
}

Cprice::Cprice()
{
	this->my_init();
}

int Cprice::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
