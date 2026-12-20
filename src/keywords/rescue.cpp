#include "rescue.h"
int Crescue::my_init(void *p)
{
	this->name = "Crescue";
	this->alias = "rescue";
	return 0;
}

Crescue::Crescue()
{
	this->my_init();
}

int Crescue::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
