#include "self.h"
int Cself::my_init(void *p)
{
	this->name = "Cself";
	this->alias = "self";
	return 0;
}

Cself::Cself()
{
	this->my_init();
}

int Cself::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
