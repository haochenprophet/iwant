#include "typeof.h"
int Ctypeof::my_init(void *p)
{
	this->name = "Ctypeof";
	this->alias = "typeof";
	return 0;
}

Ctypeof::Ctypeof()
{
	this->my_init();
}

int Ctypeof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
