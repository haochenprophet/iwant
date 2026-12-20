#include "complete.h"
int Ccomplete::my_init(void *p)
{
	this->name = "Ccomplete";
	this->alias = "complete";
	return 0;
}

Ccomplete::Ccomplete()
{
	this->my_init();
}

int Ccomplete::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
