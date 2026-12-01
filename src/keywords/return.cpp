#include "return.h"
#include "keyword_context.h"
int Creturn::my_init(void *p)
{
	this->name = "Creturn";
	this->alias = "return";
	return 0;
}

Creturn::Creturn()
{
	this->my_init();
}

int Creturn::execute(n_keyword::Ccontext *ctx)
{
	Cvalue v;
	int rc = 0;

	if (!ctx) return -1;
	if (ctx->node_child_count() > 0)
	{
		rc = keyword_eval_child(ctx, 0, v);
		if (0 != rc) return rc;//Round 074: do not mask an evaluation error as a normal return
	}
	else v = Cvalue::make_none();
	ctx->return_value = v;
	ctx->set_control(ControlFlow::return_);
	this->result = v;
	ctx->result = v;
	return rc;
}
