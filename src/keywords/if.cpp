#include "if.h"
int Cif::my_init(void *p)
{
	this->name = "Cif";
	this->alias = "if";
	return 0;
}

Cif::Cif()
{
	this->my_init();
}

int Cif::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_if(this, ctx);
}
