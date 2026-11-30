#include "_import.h"
int C_import::my_init(void *p)
{
	this->name = "C_import";
	this->alias = "_import";
	return 0;
}

C_import::C_import()
{
	this->my_init();
}

int C_import::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
