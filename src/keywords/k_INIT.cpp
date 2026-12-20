#include "k_INIT.h"
int CKINIT::my_init(void *p)
{
	this->name = "CINIT";
	this->alias = "INIT";
	return 0;
}

CKINIT::CKINIT()
{
	this->my_init();
}

int CKINIT::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
