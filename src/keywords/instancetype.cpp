#include "instancetype.h"
int Cinstancetype::my_init(void *p)
{
	this->name = "Cinstancetype";
	this->alias = "instancetype";
	return 0;
}

Cinstancetype::Cinstancetype()
{
	this->my_init();
}

int Cinstancetype::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
