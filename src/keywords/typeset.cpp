#include "typeset.h"
int Ctypeset::my_init(void *p)
{
	this->name = "Ctypeset";
	this->alias = "typeset";
	return 0;
}

Ctypeset::Ctypeset()
{
	this->my_init();
}

int Ctypeset::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
