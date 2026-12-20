#include "k__try.h"
int CK_try::my_init(void *p)
{
	this->name = "C_try";
	this->alias = "@try";
	return 0;
}

CK_try::CK_try()
{
	this->my_init();
}

int CK_try::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
