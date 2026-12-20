#include "vararg.h"
int Cvararg::my_init(void *p)
{
	this->name = "Cvararg";
	this->alias = "vararg";
	return 0;
}

Cvararg::Cvararg()
{
	this->my_init();
}

int Cvararg::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
