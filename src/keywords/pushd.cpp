#include "pushd.h"
int Cpushd::my_init(void *p)
{
	this->name = "Cpushd";
	this->alias = "pushd";
	return 0;
}

Cpushd::Cpushd()
{
	this->my_init();
}

int Cpushd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
