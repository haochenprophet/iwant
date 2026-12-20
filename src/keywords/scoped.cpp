#include "scoped.h"
int Cscoped::my_init(void *p)
{
	this->name = "Cscoped";
	this->alias = "scoped";
	return 0;
}

Cscoped::Cscoped()
{
	this->my_init();
}

int Cscoped::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
