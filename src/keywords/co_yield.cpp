#include "co_yield.h"
int Cco_yield::my_init(void *p)
{
	this->name = "Cco_yield";
	this->alias = "co_yield";
	return 0;
}

Cco_yield::Cco_yield()
{
	this->my_init();
}

int Cco_yield::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
