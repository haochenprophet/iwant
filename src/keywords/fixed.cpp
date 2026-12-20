#include "fixed.h"
int Cfixed::my_init(void *p)
{
	this->name = "Cfixed";
	this->alias = "fixed";
	return 0;
}

Cfixed::Cfixed()
{
	this->my_init();
}

int Cfixed::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
