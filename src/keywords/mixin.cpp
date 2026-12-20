#include "mixin.h"
int Cmixin::my_init(void *p)
{
	this->name = "Cmixin";
	this->alias = "mixin";
	return 0;
}

Cmixin::Cmixin()
{
	this->my_init();
}

int Cmixin::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
