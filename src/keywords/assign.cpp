#include "assign.h"
int Cassign::my_init(void *p)
{
	this->name = "Cassign";
	this->alias = "assign";
	return 0;
}

Cassign::Cassign()
{
	this->my_init();
}

int Cassign::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
