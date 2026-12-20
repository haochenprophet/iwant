#include "lazy.h"
int Clazy::my_init(void *p)
{
	this->name = "Clazy";
	this->alias = "lazy";
	return 0;
}

Clazy::Clazy()
{
	this->my_init();
}

int Clazy::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
