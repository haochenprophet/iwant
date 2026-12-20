#include "some.h"
int Csome::my_init(void *p)
{
	this->name = "Csome";
	this->alias = "some";
	return 0;
}

Csome::Csome()
{
	this->my_init();
}

int Csome::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
