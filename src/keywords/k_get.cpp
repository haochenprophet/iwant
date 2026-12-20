#include "k_get.h"
int CKget::my_init(void *p)
{
	this->name = "Cget";
	this->alias = "get";
	return 0;
}

CKget::CKget()
{
	this->my_init();
}

int CKget::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
