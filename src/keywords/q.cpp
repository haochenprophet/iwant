#include "q.h"
int Cq::my_init(void *p)
{
	this->name = "Cq";
	this->alias = "q";
	return 0;
}

Cq::Cq()
{
	this->my_init();
}

int Cq::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
