#include "k__private.h"
int CK_private::my_init(void *p)
{
	this->name = "C_private";
	this->alias = "@private";
	return 0;
}

CK_private::CK_private()
{
	this->my_init();
}

int CK_private::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
