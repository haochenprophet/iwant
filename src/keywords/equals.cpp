#include "equals.h"
int Cequals::my_init(void *p)
{
	this->name = "Cequals";
	this->alias = "equals";
	return 0;
}

Cequals::Cequals()
{
	this->my_init();
}

int Cequals::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
