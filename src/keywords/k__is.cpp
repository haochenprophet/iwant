#include "k__is.h"
int CK_is::my_init(void *p)
{
	this->name = "C_is";
	this->alias = "!is";
	return 0;
}

CK_is::CK_is()
{
	this->my_init();
}

int CK_is::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
