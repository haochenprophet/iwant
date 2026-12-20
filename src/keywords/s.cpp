#include "s.h"
int Cs::my_init(void *p)
{
	this->name = "Cs";
	this->alias = "s";
	return 0;
}

Cs::Cs()
{
	this->my_init();
}

int Cs::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
