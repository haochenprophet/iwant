#include "fallthrough.h"
int Cfallthrough::my_init(void *p)
{
	this->name = "Cfallthrough";
	this->alias = "fallthrough";
	return 0;
}

Cfallthrough::Cfallthrough()
{
	this->my_init();
}

int Cfallthrough::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
