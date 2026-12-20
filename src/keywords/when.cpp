#include "when.h"
int Cwhen::my_init(void *p)
{
	this->name = "Cwhen";
	this->alias = "when";
	return 0;
}

Cwhen::Cwhen()
{
	this->my_init();
}

int Cwhen::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
