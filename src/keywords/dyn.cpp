#include "dyn.h"
int Cdyn::my_init(void *p)
{
	this->name = "Cdyn";
	this->alias = "dyn";
	return 0;
}

Cdyn::Cdyn()
{
	this->my_init();
}

int Cdyn::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
