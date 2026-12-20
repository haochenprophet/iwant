#include "k__public.h"
int CK_public::my_init(void *p)
{
	this->name = "C_public";
	this->alias = "@public";
	return 0;
}

CK_public::CK_public()
{
	this->my_init();
}

int CK_public::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
