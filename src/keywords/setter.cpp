#include "setter.h"
int Csetter::my_init(void *p)
{
	this->name = "Csetter";
	this->alias = "setter";
	return 0;
}

Csetter::Csetter()
{
	this->my_init();
}

int Csetter::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
