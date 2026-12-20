#include "k__line.h"
int CK_line::my_init(void *p)
{
	this->name = "C_line";
	this->alias = "#line";
	return 0;
}

CK_line::CK_line()
{
	this->my_init();
}

int CK_line::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
