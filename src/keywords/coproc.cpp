#include "coproc.h"
int Ccoproc::my_init(void *p)
{
	this->name = "Ccoproc";
	this->alias = "coproc";
	return 0;
}

Ccoproc::Ccoproc()
{
	this->my_init();
}

int Ccoproc::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
