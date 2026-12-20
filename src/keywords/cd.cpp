#include "cd.h"
int Ccd::my_init(void *p)
{
	this->name = "Ccd";
	this->alias = "cd";
	return 0;
}

Ccd::Ccd()
{
	this->my_init();
}

int Ccd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
