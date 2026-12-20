#include "NaN.h"
int CNaN::my_init(void *p)
{
	this->name = "CNaN";
	this->alias = "NaN";
	return 0;
}

CNaN::CNaN()
{
	this->my_init();
}

int CNaN::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
