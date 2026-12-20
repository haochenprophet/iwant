#include "actual.h"
int Cactual::my_init(void *p)
{
	this->name = "Cactual";
	this->alias = "actual";
	return 0;
}

Cactual::Cactual()
{
	this->my_init();
}

int Cactual::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
