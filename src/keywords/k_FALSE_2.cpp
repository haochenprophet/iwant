#include "k_FALSE_2.h"
int CKFALSE::my_init(void *p)
{
	this->name = "CFALSE";
	this->alias = "FALSE";
	return 0;
}

CKFALSE::CKFALSE()
{
	this->my_init();
}

int CKFALSE::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
