#include "k__protected.h"
int CK_protected::my_init(void *p)
{
	this->name = "C_protected";
	this->alias = "@protected";
	return 0;
}

CK_protected::CK_protected()
{
	this->my_init();
}

int CK_protected::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
