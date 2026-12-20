#include "into.h"
int Cinto::my_init(void *p)
{
	this->name = "Cinto";
	this->alias = "into";
	return 0;
}

Cinto::Cinto()
{
	this->my_init();
}

int Cinto::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
