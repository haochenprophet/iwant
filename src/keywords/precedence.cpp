#include "precedence.h"
int Cprecedence::my_init(void *p)
{
	this->name = "Cprecedence";
	this->alias = "precedence";
	return 0;
}

Cprecedence::Cprecedence()
{
	this->my_init();
}

int Cprecedence::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
