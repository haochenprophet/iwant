#include "indirect.h"
int Cindirect::my_init(void *p)
{
	this->name = "Cindirect";
	this->alias = "indirect";
	return 0;
}

Cindirect::Cindirect()
{
	this->my_init();
}

int Cindirect::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
