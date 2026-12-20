#include "elsif.h"
int Celsif::my_init(void *p)
{
	this->name = "Celsif";
	this->alias = "elsif";
	return 0;
}

Celsif::Celsif()
{
	this->my_init();
}

int Celsif::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
