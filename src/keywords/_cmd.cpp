#include "_cmd.h"
int C_cmd::my_init(void *p)
{
	this->name = "C_cmd";
	this->alias = "_cmd";
	return 0;
}

C_cmd::C_cmd()
{
	this->my_init();
}

int C_cmd::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
