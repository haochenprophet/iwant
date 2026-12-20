#include "checked.h"
int Cchecked::my_init(void *p)
{
	this->name = "Cchecked";
	this->alias = "checked";
	return 0;
}

Cchecked::Cchecked()
{
	this->my_init();
}

int Cchecked::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
