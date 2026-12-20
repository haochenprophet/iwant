#include "left.h"
int Cleft::my_init(void *p)
{
	this->name = "Cleft";
	this->alias = "left";
	return 0;
}

Cleft::Cleft()
{
	this->my_init();
}

int Cleft::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
