#include "k__dynamic.h"
int CK_dynamic::my_init(void *p)
{
	this->name = "C_dynamic";
	this->alias = "@dynamic";
	return 0;
}

CK_dynamic::CK_dynamic()
{
	this->my_init();
}

int CK_dynamic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
