#include "k__property.h"
int CK_property::my_init(void *p)
{
	this->name = "C_property";
	this->alias = "@property";
	return 0;
}

CK_property::CK_property()
{
	this->my_init();
}

int CK_property::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
