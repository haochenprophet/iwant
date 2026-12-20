#include "k_time.h"
int CKtime::my_init(void *p)
{
	this->name = "Ctime";
	this->alias = "time";
	return 0;
}

CKtime::CKtime()
{
	this->my_init();
}

int CKtime::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
