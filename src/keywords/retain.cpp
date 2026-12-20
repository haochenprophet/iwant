#include "retain.h"
int Cretain::my_init(void *p)
{
	this->name = "Cretain";
	this->alias = "retain";
	return 0;
}

Cretain::Cretain()
{
	this->my_init();
}

int Cretain::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
