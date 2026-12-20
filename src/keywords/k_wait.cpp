#include "k_wait.h"
int CKwait::my_init(void *p)
{
	this->name = "Cwait";
	this->alias = "wait";
	return 0;
}

CKwait::CKwait()
{
	this->my_init();
}

int CKwait::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
