#include "char8_t.h"
int Cchar8_t::my_init(void *p)
{
	this->name = "Cchar8_t";
	this->alias = "char8_t";
	return 0;
}

Cchar8_t::Cchar8_t()
{
	this->my_init();
}

int Cchar8_t::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
