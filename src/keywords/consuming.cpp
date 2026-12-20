#include "consuming.h"
int Cconsuming::my_init(void *p)
{
	this->name = "Cconsuming";
	this->alias = "consuming";
	return 0;
}

Cconsuming::Cconsuming()
{
	this->my_init();
}

int Cconsuming::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
