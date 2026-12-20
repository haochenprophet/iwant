#include "unalias.h"
int Cunalias::my_init(void *p)
{
	this->name = "Cunalias";
	this->alias = "unalias";
	return 0;
}

Cunalias::Cunalias()
{
	this->my_init();
}

int Cunalias::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
