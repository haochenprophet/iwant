#include "fc.h"
int Cfc::my_init(void *p)
{
	this->name = "Cfc";
	this->alias = "fc";
	return 0;
}

Cfc::Cfc()
{
	this->my_init();
}

int Cfc::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
