#include "private.h"
int Cprivate::my_init(void *p)
{
	this->name = "Cprivate";
	this->alias = "private";
	return 0;
}

Cprivate::Cprivate()
{
	this->my_init();
}

int Cprivate::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
