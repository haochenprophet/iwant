#include "co_return.h"
int Cco_return::my_init(void *p)
{
	this->name = "Cco_return";
	this->alias = "co_return";
	return 0;
}

Cco_return::Cco_return()
{
	this->my_init();
}

int Cco_return::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
