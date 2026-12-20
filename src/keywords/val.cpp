#include "val.h"
int Cval::my_init(void *p)
{
	this->name = "Cval";
	this->alias = "val";
	return 0;
}

Cval::Cval()
{
	this->my_init();
}

int Cval::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
