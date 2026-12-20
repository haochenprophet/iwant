#include "never.h"
int Cnever::my_init(void *p)
{
	this->name = "Cnever";
	this->alias = "never";
	return 0;
}

Cnever::Cnever()
{
	this->my_init();
}

int Cnever::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
