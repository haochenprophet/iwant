#include "alias.h"
int Calias::my_init(void *p)
{
	this->name = "Calias";
	this->alias = "alias";
	return 0;
}

Calias::Calias()
{
	this->my_init();
}

int Calias::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
