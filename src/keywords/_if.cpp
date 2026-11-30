#include "_if.h"
int C_if::my_init(void *p)
{
	this->name = "C_if";
	this->alias = "#if";
	return 0;
}

C_if::C_if()
{
	this->my_init();
}

int C_if::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
