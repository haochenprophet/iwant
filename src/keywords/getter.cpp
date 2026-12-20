#include "getter.h"
int Cgetter::my_init(void *p)
{
	this->name = "Cgetter";
	this->alias = "getter";
	return 0;
}

Cgetter::Cgetter()
{
	this->my_init();
}

int Cgetter::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
