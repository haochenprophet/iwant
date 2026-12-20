#include "join.h"
int Cjoin::my_init(void *p)
{
	this->name = "Cjoin";
	this->alias = "join";
	return 0;
}

Cjoin::Cjoin()
{
	this->my_init();
}

int Cjoin::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
