#include "add.h"
int Cadd::my_init(void *p)
{
	this->name = "Cadd";
	this->alias = "add";
	return 0;
}

Cadd::Cadd()
{
	this->my_init();
}

int Cadd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
