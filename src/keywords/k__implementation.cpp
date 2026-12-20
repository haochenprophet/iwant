#include "k__implementation.h"
int CK_implementation::my_init(void *p)
{
	this->name = "C_implementation";
	this->alias = "@implementation";
	return 0;
}

CK_implementation::CK_implementation()
{
	this->my_init();
}

int CK_implementation::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
