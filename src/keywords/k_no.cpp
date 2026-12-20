#include "k_no.h"
int CKno::my_init(void *p)
{
	this->name = "Cno";
	this->alias = "no";
	return 0;
}

CKno::CKno()
{
	this->my_init();
}

int CKno::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
