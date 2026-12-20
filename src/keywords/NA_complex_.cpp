#include "NA_complex_.h"
int CNA_complex_::my_init(void *p)
{
	this->name = "CNA_complex_";
	this->alias = "NA_complex_";
	return 0;
}

CNA_complex_::CNA_complex_()
{
	this->my_init();
}

int CNA_complex_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
