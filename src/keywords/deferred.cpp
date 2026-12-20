#include "deferred.h"
int Cdeferred::my_init(void *p)
{
	this->name = "Cdeferred";
	this->alias = "deferred";
	return 0;
}

Cdeferred::Cdeferred()
{
	this->my_init();
}

int Cdeferred::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
