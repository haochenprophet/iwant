#include "loop.h"
int Cloop::my_init(void *p)
{
	this->name = "Cloop";
	this->alias = "loop";
	return 0;
}

Cloop::Cloop()
{
	this->my_init();
}

int Cloop::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
