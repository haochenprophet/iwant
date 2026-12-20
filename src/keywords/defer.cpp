#include "defer.h"
int Cdefer::my_init(void *p)
{
	this->name = "Cdefer";
	this->alias = "defer";
	return 0;
}

Cdefer::Cdefer()
{
	this->my_init();
}

int Cdefer::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
