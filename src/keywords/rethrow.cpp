#include "rethrow.h"
int Crethrow::my_init(void *p)
{
	this->name = "Crethrow";
	this->alias = "rethrow";
	return 0;
}

Crethrow::Crethrow()
{
	this->my_init();
}

int Crethrow::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
