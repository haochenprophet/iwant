#include "break.h"
#include "keyword_context.h"
int Cbreak::my_init(void *p)
{
	this->name = "Cbreak";
	this->alias = "break";
	return 0;
}

Cbreak::Cbreak()
{
	this->my_init();
}

int Cbreak::execute(n_keyword::Ccontext *ctx)
{
	if (!ctx) return -1;
	ctx->set_control(ControlFlow::break_);
	this->result = Cvalue::make_string("break");
	ctx->result = this->result;
	return 0;
}
