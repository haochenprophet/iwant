#include "derives.h"
int Cderives::my_init(void *p)
{
	this->name = "Cderives";
	this->alias = "derives";
	return 0;
}

Cderives::Cderives()
{
	this->my_init();
}

int Cderives::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
