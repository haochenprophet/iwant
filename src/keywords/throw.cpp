#include "throw.h"
#include "keyword_context.h"
int Cthrow::my_init(void *p)
{
	this->name = "Cthrow";
	this->alias = "throw";
	return 0;
}

Cthrow::Cthrow()
{
	this->my_init();
}

int Cthrow::execute(n_keyword::Ccontext *ctx)
{
	Cvalue v;
	int rc = 0;

	if (!ctx) return -1;
	if (ctx->node_child_count() > 0) rc = keyword_eval_child(ctx, 0, v);
	else v = Cvalue::make_none();
	this->result = v;
	ctx->result = v;
	ctx->set_control(ControlFlow::error);
	return rc;
}
