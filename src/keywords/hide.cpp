#include "hide.h"
int Chide::my_init(void *p)
{
	this->name = "Chide";
	this->alias = "hide";
	return 0;
}

Chide::Chide()
{
	this->my_init();
}

int Chide::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
