#include "global.h"
int Cglobal::my_init(void *p)
{
	this->name = "Cglobal";
	this->alias = "global";
	return 0;
}

Cglobal::Cglobal()
{
	this->my_init();
}

int Cglobal::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
