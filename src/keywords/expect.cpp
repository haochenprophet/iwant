#include "expect.h"
int Cexpect::my_init(void *p)
{
	this->name = "Cexpect";
	this->alias = "expect";
	return 0;
}

Cexpect::Cexpect()
{
	this->my_init();
}

int Cexpect::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
