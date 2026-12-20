#include "k__available.h"
int CK_available::my_init(void *p)
{
	this->name = "C_available";
	this->alias = "@available";
	return 0;
}

CK_available::CK_available()
{
	this->my_init();
}

int CK_available::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
