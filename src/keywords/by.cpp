#include "by.h"
int Cby::my_init(void *p)
{
	this->name = "Cby";
	this->alias = "by";
	return 0;
}

Cby::Cby()
{
	this->my_init();
}

int Cby::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
