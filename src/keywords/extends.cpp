#include "extends.h"
int Cextends::my_init(void *p)
{
	this->name = "Cextends";
	this->alias = "extends";
	return 0;
}

Cextends::Cextends()
{
	this->my_init();
}

int Cextends::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
