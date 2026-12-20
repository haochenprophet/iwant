#include "unowned.h"
int Cunowned::my_init(void *p)
{
	this->name = "Cunowned";
	this->alias = "unowned";
	return 0;
}

Cunowned::Cunowned()
{
	this->my_init();
}

int Cunowned::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
