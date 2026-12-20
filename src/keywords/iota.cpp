#include "iota.h"
int Ciota::my_init(void *p)
{
	this->name = "Ciota";
	this->alias = "iota";
	return 0;
}

Ciota::Ciota()
{
	this->my_init();
}

int Ciota::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
