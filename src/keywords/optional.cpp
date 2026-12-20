#include "optional.h"
int Coptional::my_init(void *p)
{
	this->name = "Coptional";
	this->alias = "optional";
	return 0;
}

Coptional::Coptional()
{
	this->my_init();
}

int Coptional::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
