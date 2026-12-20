#include "next.h"
int Cnext::my_init(void *p)
{
	this->name = "Cnext";
	this->alias = "next";
	return 0;
}

Cnext::Cnext()
{
	this->my_init();
}

int Cnext::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
