#include "k__selector.h"
int CK_selector::my_init(void *p)
{
	this->name = "C_selector";
	this->alias = "@selector";
	return 0;
}

CK_selector::CK_selector()
{
	this->my_init();
}

int CK_selector::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
