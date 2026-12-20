#include "guard.h"
int Cguard::my_init(void *p)
{
	this->name = "Cguard";
	this->alias = "guard";
	return 0;
}

Cguard::Cguard()
{
	this->my_init();
}

int Cguard::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
