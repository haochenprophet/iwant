#include "given.h"
int Cgiven::my_init(void *p)
{
	this->name = "Cgiven";
	this->alias = "given";
	return 0;
}

Cgiven::Cgiven()
{
	this->my_init();
}

int Cgiven::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
