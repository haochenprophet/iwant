#include "k_BOOL.h"
int CKBOOL::my_init(void *p)
{
	this->name = "CBOOL";
	this->alias = "BOOL";
	return 0;
}

CKBOOL::CKBOOL()
{
	this->my_init();
}

int CKBOOL::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
