#include "k__function.h"
int CK_function::my_init(void *p)
{
	this->name = "C_function";
	this->alias = "#function";
	return 0;
}

CK_function::CK_function()
{
	this->my_init();
}

int CK_function::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
