#include "constructor.h"
int Cconstructor::my_init(void *p)
{
	this->name = "Cconstructor";
	this->alias = "constructor";
	return 0;
}

Cconstructor::Cconstructor()
{
	this->my_init();
}

int Cconstructor::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
