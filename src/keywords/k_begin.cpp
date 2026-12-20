#include "k_begin.h"
int CKbegin::my_init(void *p)
{
	this->name = "Cbegin";
	this->alias = "begin";
	return 0;
}

CKbegin::CKbegin()
{
	this->my_init();
}

int CKbegin::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
