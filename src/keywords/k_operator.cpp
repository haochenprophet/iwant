#include "k_operator.h"
int CKoperator::my_init(void *p)
{
	this->name = "Coperator";
	this->alias = "operator";
	return 0;
}

CKoperator::CKoperator()
{
	this->my_init();
}

int CKoperator::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
