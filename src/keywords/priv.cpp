#include "priv.h"
int Cpriv::my_init(void *p)
{
	this->name = "Cpriv";
	this->alias = "priv";
	return 0;
}

Cpriv::Cpriv()
{
	this->my_init();
}

int Cpriv::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
