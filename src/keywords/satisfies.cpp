#include "satisfies.h"
int Csatisfies::my_init(void *p)
{
	this->name = "Csatisfies";
	this->alias = "satisfies";
	return 0;
}

Csatisfies::Csatisfies()
{
	this->my_init();
}

int Csatisfies::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
