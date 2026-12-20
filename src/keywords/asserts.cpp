#include "asserts.h"
int Casserts::my_init(void *p)
{
	this->name = "Casserts";
	this->alias = "asserts";
	return 0;
}

Casserts::Casserts()
{
	this->my_init();
}

int Casserts::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
