#include "covariant.h"
int Ccovariant::my_init(void *p)
{
	this->name = "Ccovariant";
	this->alias = "covariant";
	return 0;
}

Ccovariant::Ccovariant()
{
	this->my_init();
}

int Ccovariant::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
