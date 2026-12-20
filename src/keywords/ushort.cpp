#include "ushort.h"
int Cushort::my_init(void *p)
{
	this->name = "Cushort";
	this->alias = "ushort";
	return 0;
}

Cushort::Cushort()
{
	this->my_init();
}

int Cushort::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
