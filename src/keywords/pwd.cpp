#include "pwd.h"
int Cpwd::my_init(void *p)
{
	this->name = "Cpwd";
	this->alias = "pwd";
	return 0;
}

Cpwd::Cpwd()
{
	this->my_init();
}

int Cpwd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
