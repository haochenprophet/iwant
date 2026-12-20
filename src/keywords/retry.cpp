#include "retry.h"
int Cretry::my_init(void *p)
{
	this->name = "Cretry";
	this->alias = "retry";
	return 0;
}

Cretry::Cretry()
{
	this->my_init();
}

int Cretry::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
