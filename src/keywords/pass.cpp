#include "pass.h"
#include "keyword_context.h"
int Cpass::my_init(void *p)
{
	this->name = "Cpass";
	this->alias = "pass";
	return 0;
}

Cpass::Cpass()
{
	this->my_init();
}

int Cpass::execute(n_keyword::Ccontext *ctx)
{
	if (!ctx) return -1;
	this->result = Cvalue::make_none();
	ctx->result = this->result;
	return 0;
}
