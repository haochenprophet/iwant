#include "k__synchronized.h"
int CK_synchronized::my_init(void *p)
{
	this->name = "C_synchronized";
	this->alias = "@synchronized";
	return 0;
}

CK_synchronized::CK_synchronized()
{
	this->my_init();
}

int CK_synchronized::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
