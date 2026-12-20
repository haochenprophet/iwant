#include "noinline.h"
int Cnoinline::my_init(void *p)
{
	this->name = "Cnoinline";
	this->alias = "noinline";
	return 0;
}

Cnoinline::Cnoinline()
{
	this->my_init();
}

int Cnoinline::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
