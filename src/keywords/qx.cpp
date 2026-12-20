#include "qx.h"
int Cqx::my_init(void *p)
{
	this->name = "Cqx";
	this->alias = "qx";
	return 0;
}

Cqx::Cqx()
{
	this->my_init();
}

int Cqx::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
