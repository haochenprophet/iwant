#include "params.h"
int Cparams::my_init(void *p)
{
	this->name = "Cparams";
	this->alias = "params";
	return 0;
}

Cparams::Cparams()
{
	this->my_init();
}

int Cparams::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
