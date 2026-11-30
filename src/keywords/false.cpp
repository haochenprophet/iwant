#include "false.h"
int Cfalse::my_init(void *p)
{
	this->name = "Cfalse";
	this->alias = "false";
	return 0;
}

Cfalse::Cfalse()
{
	this->my_init();
}

int Cfalse::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
