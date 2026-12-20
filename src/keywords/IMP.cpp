#include "IMP.h"
int CIMP::my_init(void *p)
{
	this->name = "CIMP";
	this->alias = "IMP";
	return 0;
}

CIMP::CIMP()
{
	this->my_init();
}

int CIMP::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
