#include "k__synthesize.h"
int CK_synthesize::my_init(void *p)
{
	this->name = "C_synthesize";
	this->alias = "@synthesize";
	return 0;
}

CK_synthesize::CK_synthesize()
{
	this->my_init();
}

int CK_synthesize::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
