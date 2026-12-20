#include "done.h"
int Cdone::my_init(void *p)
{
	this->name = "Cdone";
	this->alias = "done";
	return 0;
}

Cdone::Cdone()
{
	this->my_init();
}

int Cdone::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
