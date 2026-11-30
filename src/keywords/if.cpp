#include "if.h"
#include "keyword_context.h"
int Cif::my_init(void *p)
{
	this->name = "Cif";
	this->alias = "if";
	return 0;
}

Cif::Cif()
{
	this->my_init();
}

int Cif::execute(n_keyword::Ccontext *ctx)
{
	Cvalue cond;
	int rc;

	if (!ctx) return -1;
	if (0 != keyword_eval_child(ctx, 0, cond)) return 1;
	if (cond.as_bool())
	{
		rc = keyword_exec_child(ctx, 1);
		this->result = Cvalue::make_bool(true);
	}
	else if (ctx->node_child_count() > 2)
	{
		rc = keyword_exec_child(ctx, 2);
		this->result = Cvalue::make_bool(false);
	}
	else
	{
		rc = 0;
		this->result = Cvalue::make_bool(false);
	}
	ctx->result = this->result;
	return rc;
}
