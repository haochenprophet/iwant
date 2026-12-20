#include "k__selector_2.h"
int CK__selector::my_init(void *p)
{
	this->name = "C_selector";
	this->alias = "#selector";
	return 0;
}

CK__selector::CK__selector()
{
	this->my_init();
}

int CK__selector::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
