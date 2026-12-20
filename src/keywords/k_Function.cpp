#include "k_Function.h"
int CKFunction::my_init(void *p)
{
	this->name = "CFunction";
	this->alias = "Function";
	return 0;
}

CKFunction::CKFunction()
{
	this->my_init();
}

int CKFunction::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
