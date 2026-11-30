#include "true.h"
int Ctrue::my_init(void *p)
{
	this->name = "Ctrue";
	this->alias = "true";
	return 0;
}

Ctrue::Ctrue()
{
	this->my_init();
}

int Ctrue::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
