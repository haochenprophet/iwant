#include "k_func.h"
int CKfunc::my_init(void *p)
{
	this->name = "Cfunc";
	this->alias = "func";
	return 0;
}

CKfunc::CKfunc()
{
	this->my_init();
}

int CKfunc::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
