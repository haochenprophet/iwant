#include "co_await.h"
int Cco_await::my_init(void *p)
{
	this->name = "Cco_await";
	this->alias = "co_await";
	return 0;
}

Cco_await::Cco_await()
{
	this->my_init();
}

int Cco_await::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
