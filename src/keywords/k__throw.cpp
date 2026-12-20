#include "k__throw.h"
int CK_throw::my_init(void *p)
{
	this->name = "C_throw";
	this->alias = "@throw";
	return 0;
}

CK_throw::CK_throw()
{
	this->my_init();
}

int CK_throw::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
