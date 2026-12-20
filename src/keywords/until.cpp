#include "until.h"
int Cuntil::my_init(void *p)
{
	this->name = "Cuntil";
	this->alias = "until";
	return 0;
}

Cuntil::Cuntil()
{
	this->my_init();
}

int Cuntil::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
