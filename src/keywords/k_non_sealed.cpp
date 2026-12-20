#include "k_non_sealed.h"
int CKnon_sealed::my_init(void *p)
{
	this->name = "Cnon_sealed";
	this->alias = "non-sealed";
	return 0;
}

CKnon_sealed::CKnon_sealed()
{
	this->my_init();
}

int CKnon_sealed::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
