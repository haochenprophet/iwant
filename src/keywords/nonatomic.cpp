#include "nonatomic.h"
int Cnonatomic::my_init(void *p)
{
	this->name = "Cnonatomic";
	this->alias = "nonatomic";
	return 0;
}

Cnonatomic::Cnonatomic()
{
	this->my_init();
}

int Cnonatomic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
