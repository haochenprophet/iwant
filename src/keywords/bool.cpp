#include "bool.h"
int Cbool::my_init(void *p)
{
	this->name = "Cbool";
	this->alias = "bool";
	return 0;
}

Cbool::Cbool()
{
	this->my_init();
}

int Cbool::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
