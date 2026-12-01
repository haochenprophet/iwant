#include "with.h"
#include "keyword_context.h"
int Cwith::my_init(void *p)
{
	this->name = "Cwith";
	this->alias = "with";
	return 0;
}

Cwith::Cwith()
{
	this->my_init();
}

int Cwith::execute(n_keyword::Ccontext *ctx)
{
	Cvalue value;
	int rc = 0;

	if (!ctx) return -1;
	if (ctx->node_child_count() < 1) return ctx->error("with needs an expression");
	if (0 != keyword_eval_child(ctx, 0, value)) return 1;
	if (ctx->node_value()[0]) ctx->declare(ctx->node_value(), value);
	if (ctx->node_child_count() > 1) rc = keyword_exec_child(ctx, 1);
	this->result = value;
	ctx->result = value;
	return rc;
}
