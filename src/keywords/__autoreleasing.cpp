#include "__autoreleasing.h"
int C__autoreleasing::my_init(void *p)
{
	this->name = "C__autoreleasing";
	this->alias = "__autoreleasing";
	return 0;
}

C__autoreleasing::C__autoreleasing()
{
	this->my_init();
}

int C__autoreleasing::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
