#include "await.h"
int Cawait::my_init(void *p)
{
	this->name = "Cawait";
	this->alias = "await";
	return 0;
}

Cawait::Cawait()
{
	this->my_init();
}

int Cawait::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
