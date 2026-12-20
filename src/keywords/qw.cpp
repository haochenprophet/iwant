#include "qw.h"
int Cqw::my_init(void *p)
{
	this->name = "Cqw";
	this->alias = "qw";
	return 0;
}

Cqw::Cqw()
{
	this->my_init();
}

int Cqw::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
