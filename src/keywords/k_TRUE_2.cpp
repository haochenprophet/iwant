#include "k_TRUE_2.h"
int CKTRUE::my_init(void *p)
{
	this->name = "CTRUE";
	this->alias = "TRUE";
	return 0;
}

CKTRUE::CKTRUE()
{
	this->my_init();
}

int CKTRUE::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
