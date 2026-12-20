#include "of.h"
int Cof::my_init(void *p)
{
	this->name = "Cof";
	this->alias = "of";
	return 0;
}

Cof::Cof()
{
	this->my_init();
}

int Cof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
