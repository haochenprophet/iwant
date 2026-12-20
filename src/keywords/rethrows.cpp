#include "rethrows.h"
int Crethrows::my_init(void *p)
{
	this->name = "Crethrows";
	this->alias = "rethrows";
	return 0;
}

Crethrows::Crethrows()
{
	this->my_init();
}

int Crethrows::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
