#include "convenience.h"
int Cconvenience::my_init(void *p)
{
	this->name = "Cconvenience";
	this->alias = "convenience";
	return 0;
}

Cconvenience::Cconvenience()
{
	this->my_init();
}

int Cconvenience::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
