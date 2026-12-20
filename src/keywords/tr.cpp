#include "tr.h"
int Ctr::my_init(void *p)
{
	this->name = "Ctr";
	this->alias = "tr";
	return 0;
}

Ctr::Ctr()
{
	this->my_init();
}

int Ctr::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
