#include "lambda.h"
int Clambda::my_init(void *p)
{
	this->name = "Clambda";
	this->alias = "lambda";
	return 0;
}

Clambda::Clambda()
{
	this->my_init();
}

int Clambda::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
