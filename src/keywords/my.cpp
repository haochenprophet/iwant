#include "my.h"
int Cmy::my_init(void *p)
{
	this->name = "Cmy";
	this->alias = "my";
	return 0;
}

Cmy::Cmy()
{
	this->my_init();
}

int Cmy::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
