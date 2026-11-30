#include "function.h"
int Cfunction::my_init(void *p)
{
	this->name = "Cfunction";
	this->alias = "function";
	return 0;
}

Cfunction::Cfunction()
{
	this->my_init();
}

int Cfunction::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
