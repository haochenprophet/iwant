#include "goto.h"
#include "keyword_context.h"
int Cgoto::my_init(void *p)
{
	this->name = "Cgoto";
	this->alias = "goto";
	return 0;
}

Cgoto::Cgoto()
{
	this->my_init();
}

int Cgoto::execute(n_keyword::Ccontext *ctx)
{
	if (!ctx) return -1;
	ctx->set_goto(ctx->node_value());
	this->result = Cvalue::make_string(ctx->node_value());
	ctx->result = this->result;
	return 0;
}
