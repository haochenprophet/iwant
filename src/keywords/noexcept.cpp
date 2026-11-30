#include "noexcept.h"
int Cnoexcept::my_init(void *p)
{
	this->name = "Cnoexcept";
	this->alias = "noexcept";
	return 0;
}

Cnoexcept::Cnoexcept()
{
	this->my_init();
}

int Cnoexcept::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
