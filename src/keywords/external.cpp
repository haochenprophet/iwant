#include "external.h"
int Cexternal::my_init(void *p)
{
	this->name = "Cexternal";
	this->alias = "external";
	return 0;
}

Cexternal::Cexternal()
{
	this->my_init();
}

int Cexternal::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
