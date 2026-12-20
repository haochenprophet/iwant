#include "CHECK.h"
int CCHECK::my_init(void *p)
{
	this->name = "CCHECK";
	this->alias = "CHECK";
	return 0;
}

CCHECK::CCHECK()
{
	this->my_init();
}

int CCHECK::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
