#include "NA_real_.h"
int CNA_real_::my_init(void *p)
{
	this->name = "CNA_real_";
	this->alias = "NA_real_";
	return 0;
}

CNA_real_::CNA_real_()
{
	this->my_init();
}

int CNA_real_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
