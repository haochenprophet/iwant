#include "endfor.h"
int Cendfor::my_init(void *p)
{
	this->name = "Cendfor";
	this->alias = "endfor";
	return 0;
}

Cendfor::Cendfor()
{
	this->my_init();
}

int Cendfor::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
