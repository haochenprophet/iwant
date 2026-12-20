#include "times.h"
int Ctimes::my_init(void *p)
{
	this->name = "Ctimes";
	this->alias = "times";
	return 0;
}

Ctimes::Ctimes()
{
	this->my_init();
}

int Ctimes::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
