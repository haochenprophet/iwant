#include "mod.h"
int Cmod::my_init(void *p)
{
	this->name = "Cmod";
	this->alias = "mod";
	return 0;
}

Cmod::Cmod()
{
	this->my_init();
}

int Cmod::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
