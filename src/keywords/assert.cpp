#include "assert.h"
int Cassert::my_init(void *p)
{
	this->name = "Cassert";
	this->alias = "assert";
	return 0;
}

Cassert::Cassert()
{
	this->my_init();
}

int Cassert::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_assert(this, ctx);
}
