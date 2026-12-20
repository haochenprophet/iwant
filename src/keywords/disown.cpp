#include "disown.h"
int Cdisown::my_init(void *p)
{
	this->name = "Cdisown";
	this->alias = "disown";
	return 0;
}

Cdisown::Cdisown()
{
	this->my_init();
}

int Cdisown::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
