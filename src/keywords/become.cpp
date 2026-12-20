#include "become.h"
int Cbecome::my_init(void *p)
{
	this->name = "Cbecome";
	this->alias = "become";
	return 0;
}

Cbecome::Cbecome()
{
	this->my_init();
}

int Cbecome::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
