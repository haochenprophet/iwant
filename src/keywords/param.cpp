#include "param.h"
int Cparam::my_init(void *p)
{
	this->name = "Cparam";
	this->alias = "param";
	return 0;
}

Cparam::Cparam()
{
	this->my_init();
}

int Cparam::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
