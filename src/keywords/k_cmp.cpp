#include "k_cmp.h"
int CKcmp::my_init(void *p)
{
	this->name = "Ccmp";
	this->alias = "cmp";
	return 0;
}

CKcmp::CKcmp()
{
	this->my_init();
}

int CKcmp::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
