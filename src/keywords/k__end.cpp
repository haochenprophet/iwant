#include "k__end.h"
int CK_end::my_init(void *p)
{
	this->name = "C_end";
	this->alias = "@end";
	return 0;
}

CK_end::CK_end()
{
	this->my_init();
}

int CK_end::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
