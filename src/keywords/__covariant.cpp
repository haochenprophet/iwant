#include "__covariant.h"
int C__covariant::my_init(void *p)
{
	this->name = "C__covariant";
	this->alias = "__covariant";
	return 0;
}

C__covariant::C__covariant()
{
	this->my_init();
}

int C__covariant::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
