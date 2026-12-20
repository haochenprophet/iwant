#include "ref.h"
int Cref::my_init(void *p)
{
	this->name = "Cref";
	this->alias = "ref";
	return 0;
}

Cref::Cref()
{
	this->my_init();
}

int Cref::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
