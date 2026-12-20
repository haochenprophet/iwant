#include "out.h"
int Cout::my_init(void *p)
{
	this->name = "Cout";
	this->alias = "out";
	return 0;
}

Cout::Cout()
{
	this->my_init();
}

int Cout::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
