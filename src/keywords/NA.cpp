#include "NA.h"
int CNA::my_init(void *p)
{
	this->name = "CNA";
	this->alias = "NA";
	return 0;
}

CNA::CNA()
{
	this->my_init();
}

int CNA::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
