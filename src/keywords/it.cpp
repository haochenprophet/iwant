#include "it.h"
int Cit::my_init(void *p)
{
	this->name = "Cit";
	this->alias = "it";
	return 0;
}

Cit::Cit()
{
	this->my_init();
}

int Cit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
