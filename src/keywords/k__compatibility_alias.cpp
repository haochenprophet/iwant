#include "k__compatibility_alias.h"
int CK_compatibility_alias::my_init(void *p)
{
	this->name = "C_compatibility_alias";
	this->alias = "@compatibility_alias";
	return 0;
}

CK_compatibility_alias::CK_compatibility_alias()
{
	this->my_init();
}

int CK_compatibility_alias::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
