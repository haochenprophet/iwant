#include "k__class.h"
int CK_class::my_init(void *p)
{
	this->name = "C_class";
	this->alias = "@class";
	return 0;
}

CK_class::CK_class()
{
	this->my_init();
}

int CK_class::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
