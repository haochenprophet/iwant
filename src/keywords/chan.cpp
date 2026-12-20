#include "chan.h"
int Cchan::my_init(void *p)
{
	this->name = "Cchan";
	this->alias = "chan";
	return 0;
}

Cchan::Cchan()
{
	this->my_init();
}

int Cchan::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
