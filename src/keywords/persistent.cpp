#include "persistent.h"
int Cpersistent::my_init(void *p)
{
	this->name = "Cpersistent";
	this->alias = "persistent";
	return 0;
}

Cpersistent::Cpersistent()
{
	this->my_init();
}

int Cpersistent::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
