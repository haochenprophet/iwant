#include "k__package.h"
int CK_package::my_init(void *p)
{
	this->name = "C_package";
	this->alias = "@package";
	return 0;
}

CK_package::CK_package()
{
	this->my_init();
}

int CK_package::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
