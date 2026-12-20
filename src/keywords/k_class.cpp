#include "k_class.h"
int CKclass::my_init(void *p)
{
	this->name = "Cclass";
	this->alias = "class";
	return 0;
}

CKclass::CKclass()
{
	this->my_init();
}

int CKclass::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_class(this, ctx);
}
