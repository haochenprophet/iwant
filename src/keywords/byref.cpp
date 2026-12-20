#include "byref.h"
int Cbyref::my_init(void *p)
{
	this->name = "Cbyref";
	this->alias = "byref";
	return 0;
}

Cbyref::Cbyref()
{
	this->my_init();
}

int Cbyref::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
