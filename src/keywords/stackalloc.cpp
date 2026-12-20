#include "stackalloc.h"
int Cstackalloc::my_init(void *p)
{
	this->name = "Cstackalloc";
	this->alias = "stackalloc";
	return 0;
}

Cstackalloc::Cstackalloc()
{
	this->my_init();
}

int Cstackalloc::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
