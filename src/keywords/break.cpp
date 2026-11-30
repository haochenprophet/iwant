#include "break.h"
int Cbreak::my_init(void *p)
{
	this->name = "Cbreak";
	this->alias = "break";
	return 0;
}

Cbreak::Cbreak()
{
	this->my_init();
}

int Cbreak::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_break(this, ctx);
}
