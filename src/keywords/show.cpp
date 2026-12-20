#include "show.h"
int Cshow::my_init(void *p)
{
	this->name = "Cshow";
	this->alias = "show";
	return 0;
}

Cshow::Cshow()
{
	this->my_init();
}

int Cshow::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
