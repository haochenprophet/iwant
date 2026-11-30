#include "_ifndef.h"
int C_ifndef::my_init(void *p)
{
	this->name = "C_ifndef";
	this->alias = "#ifndef";
	return 0;
}

C_ifndef::C_ifndef()
{
	this->my_init();
}

int C_ifndef::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
