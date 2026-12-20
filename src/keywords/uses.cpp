#include "uses.h"
int Cuses::my_init(void *p)
{
	this->name = "Cuses";
	this->alias = "uses";
	return 0;
}

Cuses::Cuses()
{
	this->my_init();
}

int Cuses::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
