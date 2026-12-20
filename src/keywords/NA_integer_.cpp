#include "NA_integer_.h"
int CNA_integer_::my_init(void *p)
{
	this->name = "CNA_integer_";
	this->alias = "NA_integer_";
	return 0;
}

CNA_integer_::CNA_integer_()
{
	this->my_init();
}

int CNA_integer_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
