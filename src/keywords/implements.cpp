#include "implements.h"
int Cimplements::my_init(void *p)
{
	this->name = "Cimplements";
	this->alias = "implements";
	return 0;
}

Cimplements::Cimplements()
{
	this->my_init();
}

int Cimplements::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
