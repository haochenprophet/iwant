#include "else.h"
int Celse::my_init(void *p)
{
	this->name = "Celse";
	this->alias = "else";
	return 0;
}

Celse::Celse()
{
	this->my_init();
}

int Celse::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_noop(this, ctx);
}
