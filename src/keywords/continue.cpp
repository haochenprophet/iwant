#include "continue.h"
#include "keyword_context.h"
int Ccontinue::my_init(void *p)
{
	this->name = "Ccontinue";
	this->alias = "continue";
	return 0;
}

Ccontinue::Ccontinue()
{
	this->my_init();
}

int Ccontinue::execute(n_keyword::Ccontext *ctx)
{
	if (!ctx) return -1;
	ctx->set_control(ControlFlow::continue_);
	this->result = Cvalue::make_string("continue");
	ctx->result = this->result;
	return 0;
}
