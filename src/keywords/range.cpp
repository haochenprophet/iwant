#include "range.h"
int Crange::my_init(void *p)
{
	this->name = "Crange";
	this->alias = "range";
	return 0;
}

Crange::Crange()
{
	this->my_init();
}

int Crange::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
