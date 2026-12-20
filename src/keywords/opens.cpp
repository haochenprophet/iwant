#include "opens.h"
int Copens::my_init(void *p)
{
	this->name = "Copens";
	this->alias = "opens";
	return 0;
}

Copens::Copens()
{
	this->my_init();
}

int Copens::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
