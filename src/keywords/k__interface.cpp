#include "k__interface.h"
int CK_interface::my_init(void *p)
{
	this->name = "C_interface";
	this->alias = "@interface";
	return 0;
}

CK_interface::CK_interface()
{
	this->my_init();
}

int CK_interface::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
