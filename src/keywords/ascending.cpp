#include "ascending.h"
int Cascending::my_init(void *p)
{
	this->name = "Cascending";
	this->alias = "ascending";
	return 0;
}

Cascending::Cascending()
{
	this->my_init();
}

int Cascending::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
