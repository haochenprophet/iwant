#include "deinit.h"
int Cdeinit::my_init(void *p)
{
	this->name = "Cdeinit";
	this->alias = "deinit";
	return 0;
}

Cdeinit::Cdeinit()
{
	this->my_init();
}

int Cdeinit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
