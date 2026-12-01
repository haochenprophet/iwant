#include "throw.h"
#include "keyword_context.h"
int Cthrow::my_init(void *p)
{
	this->name = "Cthrow";
	this->alias = "throw";
	return 0;
}

Cthrow::Cthrow()
{
	this->my_init();
}

int Cthrow::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_raise(this, ctx);//Round 076: set control AND report a non-zero rc with a message
}
