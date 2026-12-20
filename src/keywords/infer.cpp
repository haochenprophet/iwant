#include "infer.h"
int Cinfer::my_init(void *p)
{
	this->name = "Cinfer";
	this->alias = "infer";
	return 0;
}

Cinfer::Cinfer()
{
	this->my_init();
}

int Cinfer::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
