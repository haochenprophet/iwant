#include "implicit.h"
int Cimplicit::my_init(void *p)
{
	this->name = "Cimplicit";
	this->alias = "implicit";
	return 0;
}

Cimplicit::Cimplicit()
{
	this->my_init();
}

int Cimplicit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
