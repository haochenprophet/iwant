#include "k_test.h"
int CKtest::my_init(void *p)
{
	this->name = "Ctest";
	this->alias = "test";
	return 0;
}

CKtest::CKtest()
{
	this->my_init();
}

int CKtest::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
