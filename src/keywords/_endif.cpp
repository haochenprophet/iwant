#include "_endif.h"
int C_endif::my_init(void *p)
{
	this->name = "C_endif";
	this->alias = "#endif";
	return 0;
}

C_endif::C_endif()
{
	this->my_init();
}

int C_endif::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
