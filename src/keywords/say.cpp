#include "say.h"
int Csay::my_init(void *p)
{
	this->name = "Csay";
	this->alias = "say";
	return 0;
}

Csay::Csay()
{
	this->my_init();
}

int Csay::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
