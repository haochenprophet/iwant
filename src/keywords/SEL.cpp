#include "SEL.h"
int CSEL::my_init(void *p)
{
	this->name = "CSEL";
	this->alias = "SEL";
	return 0;
}

CSEL::CSEL()
{
	this->my_init();
}

int CSEL::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
