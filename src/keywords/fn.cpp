#include "fn.h"
int Cfn::my_init(void *p)
{
	this->name = "Cfn";
	this->alias = "fn";
	return 0;
}

Cfn::Cfn()
{
	this->my_init();
}

int Cfn::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
