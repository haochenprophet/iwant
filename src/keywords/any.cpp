#include "any.h"
int Cany::my_init(void *p)
{
	this->name = "Cany";
	this->alias = "any";
	return 0;
}

Cany::Cany()
{
	this->my_init();
}

int Cany::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
