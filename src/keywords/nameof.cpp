#include "nameof.h"
int Cnameof::my_init(void *p)
{
	this->name = "Cnameof";
	this->alias = "nameof";
	return 0;
}

Cnameof::Cnameof()
{
	this->my_init();
}

int Cnameof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
