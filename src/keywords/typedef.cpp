#include "typedef.h"
int Ctypedef::my_init(void *p)
{
	this->name = "Ctypedef";
	this->alias = "typedef";
	return 0;
}

Ctypedef::Ctypedef()
{
	this->my_init();
}

int Ctypedef::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_typedef(this, ctx);
}
