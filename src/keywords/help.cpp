#include "help.h"
int Chelp::my_init(void *p)
{
	this->name = "Chelp";
	this->alias = "help";
	return 0;
}

Chelp::Chelp()
{
	this->my_init();
}

int Chelp::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
