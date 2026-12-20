#include "undefined.h"
int Cundefined::my_init(void *p)
{
	this->name = "Cundefined";
	this->alias = "undefined";
	return 0;
}

Cundefined::Cundefined()
{
	this->my_init();
}

int Cundefined::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
