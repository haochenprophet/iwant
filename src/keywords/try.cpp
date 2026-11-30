#include "try.h"
#include "keyword_context.h"
int Ctry::my_init(void *p)
{
	this->name = "Ctry";
	this->alias = "try";
	return 0;
}

Ctry::Ctry()
{
	this->my_init();
}

int Ctry::execute(n_keyword::Ccontext *ctx)
{
	bool caught = false;
	int rc;
	int i;

	if (!ctx) return -1;
	rc = keyword_exec_child(ctx, 0);
	if (ctx->control == ControlFlow::error)
	{
		for (i = 1; i < ctx->node_child_count(); ++i)
		{
			if (0 == strcmp(ctx->node_child_kind(i), "Catch"))
			{
				void *catch_node = ctx->node_child(i);
				ctx->reset_control();
				if (ctx->node_child_count(catch_node) > 0)
					rc = ctx->exec(ctx->node_child(catch_node, 0));
				caught = true;
				break;
			}
		}
	}
	for (i = 1; i < ctx->node_child_count(); ++i)
	{
		if (0 == strcmp(ctx->node_child_kind(i), "Finally"))
		{
			void *finally_node = ctx->node_child(i);
			int frc = 0;
			if (ctx->node_child_count(finally_node) > 0)
				frc = ctx->exec(ctx->node_child(finally_node, 0));
			if (0 != frc) rc = frc;
		}
	}
	if (ctx->control == ControlFlow::error && !caught) return 1;
	this->result = Cvalue::make_string(caught ? "caught" : "none");
	ctx->result = this->result;
	return rc;
}
