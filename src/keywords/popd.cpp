#include "popd.h"
int Cpopd::my_init(void *p)
{
	this->name = "Cpopd";
	this->alias = "popd";
	return 0;
}

Cpopd::Cpopd()
{
	this->my_init();
}

int Cpopd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
