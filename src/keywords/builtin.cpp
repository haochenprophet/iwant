#include "builtin.h"
int Cbuiltin::my_init(void *p)
{
	this->name = "Cbuiltin";
	this->alias = "builtin";
	return 0;
}

Cbuiltin::Cbuiltin()
{
	this->my_init();
}

int Cbuiltin::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
