#include "bitor.h"
int Cbitor::my_init(void *p)
{
	this->name = "Cbitor";
	this->alias = "bitor";
	return 0;
}

Cbitor::Cbitor()
{
	this->my_init();
}

int Cbitor::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
