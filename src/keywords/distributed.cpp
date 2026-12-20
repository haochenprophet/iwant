#include "distributed.h"
int Cdistributed::my_init(void *p)
{
	this->name = "Cdistributed";
	this->alias = "distributed";
	return 0;
}

Cdistributed::Cdistributed()
{
	this->my_init();
}

int Cdistributed::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
