#include "base.h"
int Cbase::my_init(void *p)
{
	this->name = "Cbase";
	this->alias = "base";
	return 0;
}

Cbase::Cbase()
{
	this->my_init();
}

int Cbase::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
