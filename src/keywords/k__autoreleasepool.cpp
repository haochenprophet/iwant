#include "k__autoreleasepool.h"
int CK_autoreleasepool::my_init(void *p)
{
	this->name = "C_autoreleasepool";
	this->alias = "@autoreleasepool";
	return 0;
}

CK_autoreleasepool::CK_autoreleasepool()
{
	this->my_init();
}

int CK_autoreleasepool::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
