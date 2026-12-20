#include "k_NULL.h"
int CKNULL::my_init(void *p)
{
	this->name = "CNULL";
	this->alias = "NULL";
	return 0;
}

CKNULL::CKNULL()
{
	this->my_init();
}

int CKNULL::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
