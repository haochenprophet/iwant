#include "UNITCHECK.h"
int CUNITCHECK::my_init(void *p)
{
	this->name = "CUNITCHECK";
	this->alias = "UNITCHECK";
	return 0;
}

CUNITCHECK::CUNITCHECK()
{
	this->my_init();
}

int CUNITCHECK::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
