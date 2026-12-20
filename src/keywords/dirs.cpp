#include "dirs.h"
int Cdirs::my_init(void *p)
{
	this->name = "Cdirs";
	this->alias = "dirs";
	return 0;
}

Cdirs::Cdirs()
{
	this->my_init();
}

int Cdirs::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
