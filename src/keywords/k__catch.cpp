#include "k__catch.h"
int CK_catch::my_init(void *p)
{
	this->name = "C_catch";
	this->alias = "@catch";
	return 0;
}

CK_catch::CK_catch()
{
	this->my_init();
}

int CK_catch::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
