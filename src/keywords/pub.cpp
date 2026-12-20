#include "pub.h"
int Cpub::my_init(void *p)
{
	this->name = "Cpub";
	this->alias = "pub";
	return 0;
}

Cpub::Cpub()
{
	this->my_init();
}

int Cpub::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
