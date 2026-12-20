#include "arguments.h"
int Carguments::my_init(void *p)
{
	this->name = "Carguments";
	this->alias = "arguments";
	return 0;
}

Carguments::Carguments()
{
	this->my_init();
}

int Carguments::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
