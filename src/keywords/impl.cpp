#include "impl.h"
int Cimpl::my_init(void *p)
{
	this->name = "Cimpl";
	this->alias = "impl";
	return 0;
}

Cimpl::Cimpl()
{
	this->my_init();
}

int Cimpl::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
