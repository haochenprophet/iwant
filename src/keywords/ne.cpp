#include "ne.h"
int Cne::my_init(void *p)
{
	this->name = "Cne";
	this->alias = "ne";
	return 0;
}

Cne::Cne()
{
	this->my_init();
}

int Cne::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
