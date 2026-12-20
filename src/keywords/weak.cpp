#include "weak.h"
int Cweak::my_init(void *p)
{
	this->name = "Cweak";
	this->alias = "weak";
	return 0;
}

Cweak::Cweak()
{
	this->my_init();
}

int Cweak::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
