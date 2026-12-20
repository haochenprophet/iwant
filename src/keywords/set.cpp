#include "set.h"
int Cset::my_init(void *p)
{
	this->name = "Cset";
	this->alias = "set";
	return 0;
}

Cset::Cset()
{
	this->my_init();
}

int Cset::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
