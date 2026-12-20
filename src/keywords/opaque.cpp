#include "opaque.h"
int Copaque::my_init(void *p)
{
	this->name = "Copaque";
	this->alias = "opaque";
	return 0;
}

Copaque::Copaque()
{
	this->my_init();
}

int Copaque::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
