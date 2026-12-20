#include "unmanaged.h"
int Cunmanaged::my_init(void *p)
{
	this->name = "Cunmanaged";
	this->alias = "unmanaged";
	return 0;
}

Cunmanaged::Cunmanaged()
{
	this->my_init();
}

int Cunmanaged::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
