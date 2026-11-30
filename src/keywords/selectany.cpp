#include "selectany.h"
int Cselectany::my_init(void *p)
{
	this->name = "Cselectany";
	this->alias = "selectany";
	return 0;
}

Cselectany::Cselectany()
{
	this->my_init();
}

int Cselectany::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
