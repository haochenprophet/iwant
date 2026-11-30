#include "namespace.h"
int Cnamespace::my_init(void *p)
{
	this->name = "Cnamespace";
	this->alias = "namespace";
	return 0;
}

Cnamespace::Cnamespace()
{
	this->my_init();
}

int Cnamespace::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
