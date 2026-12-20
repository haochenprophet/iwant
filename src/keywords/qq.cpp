#include "qq.h"
int Cqq::my_init(void *p)
{
	this->name = "Cqq";
	this->alias = "qq";
	return 0;
}

Cqq::Cqq()
{
	this->my_init();
}

int Cqq::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
