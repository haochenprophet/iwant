#include "open.h"
int Copen::my_init(void *p)
{
	this->name = "Copen";
	this->alias = "open";
	return 0;
}

Copen::Copen()
{
	this->my_init();
}

int Copen::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
