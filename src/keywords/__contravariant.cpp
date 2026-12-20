#include "__contravariant.h"
int C__contravariant::my_init(void *p)
{
	this->name = "C__contravariant";
	this->alias = "__contravariant";
	return 0;
}

C__contravariant::C__contravariant()
{
	this->my_init();
}

int C__contravariant::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
