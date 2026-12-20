#include "k__required.h"
int CK_required::my_init(void *p)
{
	this->name = "C_required";
	this->alias = "@required";
	return 0;
}

CK_required::CK_required()
{
	this->my_init();
}

int CK_required::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
