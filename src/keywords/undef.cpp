#include "undef.h"
int Cundef::my_init(void *p)
{
	this->name = "Cundef";
	this->alias = "undef";
	return 0;
}

Cundef::Cundef()
{
	this->my_init();
}

int Cundef::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
