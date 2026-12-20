#include "permits.h"
int Cpermits::my_init(void *p)
{
	this->name = "Cpermits";
	this->alias = "permits";
	return 0;
}

Cpermits::Cpermits()
{
	this->my_init();
}

int Cpermits::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
