#include "unless.h"
int Cunless::my_init(void *p)
{
	this->name = "Cunless";
	this->alias = "unless";
	return 0;
}

Cunless::Cunless()
{
	this->my_init();
}

int Cunless::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
