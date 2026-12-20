#include "init.h"
int Cinit::my_init(void *p)
{
	this->name = "Cinit";
	this->alias = "init";
	return 0;
}

Cinit::Cinit()
{
	this->my_init();
}

int Cinit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
