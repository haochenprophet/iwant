#include "actor.h"
int Cactor::my_init(void *p)
{
	this->name = "Cactor";
	this->alias = "actor";
	return 0;
}

Cactor::Cactor()
{
	this->my_init();
}

int Cactor::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
