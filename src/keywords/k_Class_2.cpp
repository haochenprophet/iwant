#include "k_Class_2.h"
int CKClass::my_init(void *p)
{
	this->name = "CClass";
	this->alias = "Class";
	return 0;
}

CKClass::CKClass()
{
	this->my_init();
}

int CKClass::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
