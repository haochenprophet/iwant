#include "fi.h"
int Cfi::my_init(void *p)
{
	this->name = "Cfi";
	this->alias = "fi";
	return 0;
}

Cfi::Cfi()
{
	this->my_init();
}

int Cfi::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
