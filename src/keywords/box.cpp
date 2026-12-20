#include "box.h"
int Cbox::my_init(void *p)
{
	this->name = "Cbox";
	this->alias = "box";
	return 0;
}

Cbox::Cbox()
{
	this->my_init();
}

int Cbox::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
