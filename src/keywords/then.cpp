#include "then.h"
int Cthen::my_init(void *p)
{
	this->name = "Cthen";
	this->alias = "then";
	return 0;
}

Cthen::Cthen()
{
	this->my_init();
}

int Cthen::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
