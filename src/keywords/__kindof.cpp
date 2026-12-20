#include "__kindof.h"
int C__kindof::my_init(void *p)
{
	this->name = "C__kindof";
	this->alias = "__kindof";
	return 0;
}

C__kindof::C__kindof()
{
	this->my_init();
}

int C__kindof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
