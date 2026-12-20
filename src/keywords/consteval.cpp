#include "consteval.h"
int Cconsteval::my_init(void *p)
{
	this->name = "Cconsteval";
	this->alias = "consteval";
	return 0;
}

Cconsteval::Cconsteval()
{
	this->my_init();
}

int Cconsteval::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
