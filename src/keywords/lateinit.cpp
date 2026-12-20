#include "lateinit.h"
int Clateinit::my_init(void *p)
{
	this->name = "Clateinit";
	this->alias = "lateinit";
	return 0;
}

Clateinit::Clateinit()
{
	this->my_init();
}

int Clateinit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
