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
		if (!caught && ctx->control == ControlFlow::none &&
			0 == strcmp(ctx->node_child_kind(i), "Else"))
		{
			void *else_node = ctx->node_child(i);
			if (ctx->node_child_count(else_node) > 0)
				rc = ctx->exec(ctx->node_child(else_node, 0));
		}
	}
	for (i = 1; i < ctx->node_child_count(); ++i)
	{
		if (0 == strcmp(ctx->node_child_kind(i), "Finally"))
		{
			void *finally_node = ctx->node_child(i);
			ControlFlow saved = ctx->control;
			int frc = 0;
			ctx->reset_control();
			if (ctx->node_child_count(finally_node) > 0)
				frc = ctx->exec(ctx->node_child(finally_node, 0));
			if (ctx->control == ControlFlow::none) ctx->set_control(saved);
			if (0 != frc) rc = frc;
		}
	}
	if (ctx->control == ControlFlow::error && !caught) return 1;
	this->result = Cvalue::make_string(caught ? "caught" : "none");
	ctx->result = this->result;
	return rc;
}
