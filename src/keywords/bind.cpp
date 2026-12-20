#include "bind.h"
int Cbind::my_init(void *p)
{
	this->name = "Cbind";
	this->alias = "bind";
	return 0;
}

Cbind::Cbind()
{
	this->my_init();
}

int Cbind::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
