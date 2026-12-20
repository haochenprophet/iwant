#include "ulimit.h"
int Culimit::my_init(void *p)
{
	this->name = "Culimit";
	this->alias = "ulimit";
	return 0;
}

Culimit::Culimit()
{
	this->my_init();
}

int Culimit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
