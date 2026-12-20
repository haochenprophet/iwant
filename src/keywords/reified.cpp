#include "reified.h"
int Creified::my_init(void *p)
{
	this->name = "Creified";
	this->alias = "reified";
	return 0;
}

Creified::Creified()
{
	this->my_init();
}

int Creified::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
