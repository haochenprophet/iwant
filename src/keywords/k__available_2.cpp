#include "k__available_2.h"
int CK__available::my_init(void *p)
{
	this->name = "C_available";
	this->alias = "#available";
	return 0;
}

CK__available::CK__available()
{
	this->my_init();
}

int CK__available::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
