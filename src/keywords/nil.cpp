#include "nil.h"
int Cnil::my_init(void *p)
{
	this->name = "Cnil";
	this->alias = "nil";
	return 0;
}

Cnil::Cnil()
{
	this->my_init();
}

int Cnil::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
