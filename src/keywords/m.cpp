#include "m.h"
int Cm::my_init(void *p)
{
	this->name = "Cm";
	this->alias = "m";
	return 0;
}

Cm::Cm()
{
	this->my_init();
}

int Cm::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
