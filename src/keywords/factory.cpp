#include "factory.h"
int Cfactory::my_init(void *p)
{
	this->name = "Cfactory";
	this->alias = "factory";
	return 0;
}

Cfactory::Cfactory()
{
	this->my_init();
}

int Cfactory::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
