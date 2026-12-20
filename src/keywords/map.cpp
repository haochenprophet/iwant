#include "map.h"
int Cmap::my_init(void *p)
{
	this->name = "Cmap";
	this->alias = "map";
	return 0;
}

Cmap::Cmap()
{
	this->my_init();
}

int Cmap::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
