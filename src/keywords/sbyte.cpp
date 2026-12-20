#include "sbyte.h"
int Csbyte::my_init(void *p)
{
	this->name = "Csbyte";
	this->alias = "sbyte";
	return 0;
}

Csbyte::Csbyte()
{
	this->my_init();
}

int Csbyte::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
