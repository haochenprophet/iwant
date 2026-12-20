#include "inner.h"
int Cinner::my_init(void *p)
{
	this->name = "Cinner";
	this->alias = "inner";
	return 0;
}

Cinner::Cinner()
{
	this->my_init();
}

int Cinner::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
