#include "k__in.h"
int CK_in::my_init(void *p)
{
	this->name = "C_in";
	this->alias = "!in";
	return 0;
}

CK_in::CK_in()
{
	this->my_init();
}

int CK_in::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
