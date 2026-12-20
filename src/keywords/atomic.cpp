#include "atomic.h"
int Catomic::my_init(void *p)
{
	this->name = "Catomic";
	this->alias = "atomic";
	return 0;
}

Catomic::Catomic()
{
	this->my_init();
}

int Catomic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
