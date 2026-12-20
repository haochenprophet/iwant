#include "YES.h"
int CYES::my_init(void *p)
{
	this->name = "CYES";
	this->alias = "YES";
	return 0;
}

CYES::CYES()
{
	this->my_init();
}

int CYES::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
