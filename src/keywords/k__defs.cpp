#include "k__defs.h"
int CK_defs::my_init(void *p)
{
	this->name = "C_defs";
	this->alias = "@defs";
	return 0;
}

CK_defs::CK_defs()
{
	this->my_init();
}

int CK_defs::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
