#include "read.h"
int Cread::my_init(void *p)
{
	this->name = "Cread";
	this->alias = "read";
	return 0;
}

Cread::Cread()
{
	this->my_init();
}

int Cread::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
