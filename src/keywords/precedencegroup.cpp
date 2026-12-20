#include "precedencegroup.h"
int Cprecedencegroup::my_init(void *p)
{
	this->name = "Cprecedencegroup";
	this->alias = "precedencegroup";
	return 0;
}

Cprecedencegroup::Cprecedencegroup()
{
	this->my_init();
}

int Cprecedencegroup::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
