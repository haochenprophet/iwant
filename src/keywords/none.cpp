#include "none.h"
int Cnone::my_init(void *p)
{
	this->name = "Cnone";
	this->alias = "none";
	return 0;
}

Cnone::Cnone()
{
	this->my_init();
}

int Cnone::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
