#include "compopt.h"
int Ccompopt::my_init(void *p)
{
	this->name = "Ccompopt";
	this->alias = "compopt";
	return 0;
}

Ccompopt::Ccompopt()
{
	this->my_init();
}

int Ccompopt::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
