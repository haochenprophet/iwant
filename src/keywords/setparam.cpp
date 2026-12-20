#include "setparam.h"
int Csetparam::my_init(void *p)
{
	this->name = "Csetparam";
	this->alias = "setparam";
	return 0;
}

Csetparam::Csetparam()
{
	this->my_init();
}

int Csetparam::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
