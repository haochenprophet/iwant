#include "isolated.h"
int Cisolated::my_init(void *p)
{
	this->name = "Cisolated";
	this->alias = "isolated";
	return 0;
}

Cisolated::Cisolated()
{
	this->my_init();
}

int Cisolated::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
