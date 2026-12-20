#include "getopts.h"
int Cgetopts::my_init(void *p)
{
	this->name = "Cgetopts";
	this->alias = "getopts";
	return 0;
}

Cgetopts::Cgetopts()
{
	this->my_init();
}

int Cgetopts::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
