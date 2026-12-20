#include "local.h"
int Clocal::my_init(void *p)
{
	this->name = "Clocal";
	this->alias = "local";
	return 0;
}

Clocal::Clocal()
{
	this->my_init();
}

int Clocal::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
