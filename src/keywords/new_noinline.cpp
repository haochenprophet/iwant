#include "new_noinline.h"
int Cnew_noinline::my_init(void *p)
{
	this->name = "Cnew_noinline";
	this->alias = "new_noinline";
	return 0;
}

Cnew_noinline::Cnew_noinline()
{
	this->my_init();
}

int Cnew_noinline::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
