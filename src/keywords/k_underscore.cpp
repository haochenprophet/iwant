#include "k_underscore.h"
int CKunderscore::my_init(void *p)
{
	this->name = "C_";
	this->alias = "_";
	return 0;
}

CKunderscore::CKunderscore()
{
	this->my_init();
}

int CKunderscore::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
