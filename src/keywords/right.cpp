#include "right.h"
int Cright::my_init(void *p)
{
	this->name = "Cright";
	this->alias = "right";
	return 0;
}

Cright::Cright()
{
	this->my_init();
}

int Cright::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
