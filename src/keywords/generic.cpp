#include "generic.h"
int Cgeneric::my_init(void *p)
{
	this->name = "Cgeneric";
	this->alias = "generic";
	return 0;
}

Cgeneric::Cgeneric()
{
	this->my_init();
}

int Cgeneric::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
