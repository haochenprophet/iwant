#include "k__optional.h"
int CK_optional::my_init(void *p)
{
	this->name = "C_optional";
	this->alias = "@optional";
	return 0;
}

CK_optional::CK_optional()
{
	this->my_init();
}

int CK_optional::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
