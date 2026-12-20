#include "on.h"
int Con::my_init(void *p)
{
	this->name = "Con";
	this->alias = "on";
	return 0;
}

Con::Con()
{
	this->my_init();
}

int Con::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
