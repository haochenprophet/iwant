#include "lock.h"
int Clock::my_init(void *p)
{
	this->name = "Clock";
	this->alias = "lock";
	return 0;
}

Clock::Clock()
{
	this->my_init();
}

int Clock::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
