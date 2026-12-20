#include "k_copy.h"
int CKcopy::my_init(void *p)
{
	this->name = "Ccopy";
	this->alias = "copy";
	return 0;
}

CKcopy::CKcopy()
{
	this->my_init();
}

int CKcopy::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
