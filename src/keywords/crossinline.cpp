#include "crossinline.h"
int Ccrossinline::my_init(void *p)
{
	this->name = "Ccrossinline";
	this->alias = "crossinline";
	return 0;
}

Ccrossinline::Ccrossinline()
{
	this->my_init();
}

int Ccrossinline::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
