#include "k_field.h"
int CKfield::my_init(void *p)
{
	this->name = "Cfield";
	this->alias = "field";
	return 0;
}

CKfield::CKfield()
{
	this->my_init();
}

int CKfield::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
