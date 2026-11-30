#include "inline.h"
int Cinline::my_init(void *p)
{
	this->name = "Cinline";
	this->alias = "inline";
	return 0;
}

Cinline::Cinline()
{
	this->my_init();
}

int Cinline::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
