#include "_line.h"
int C_line::my_init(void *p)
{
	this->name = "C_line";
	this->alias = "_line";
	return 0;
}

C_line::C_line()
{
	this->my_init();
}

int C_line::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
