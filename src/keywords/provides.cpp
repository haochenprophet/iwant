#include "provides.h"
int Cprovides::my_init(void *p)
{
	this->name = "Cprovides";
	this->alias = "provides";
	return 0;
}

Cprovides::Cprovides()
{
	this->my_init();
}

int Cprovides::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
