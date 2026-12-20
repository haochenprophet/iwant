#include "partial.h"
int Cpartial::my_init(void *p)
{
	this->name = "Cpartial";
	this->alias = "partial";
	return 0;
}

Cpartial::Cpartial()
{
	this->my_init();
}

int Cpartial::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
