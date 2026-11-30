#include "switch.h"
#include "keyword_context.h"
int Cswitch::my_init(void *p)
{
	this->name = "Cswitch";
	this->alias = "switch";
	return 0;
}

Cswitch::Cswitch()
{
	this->my_init();
}

int Cswitch::execute(n_keyword::Ccontext *ctx)
{
	Cvalue cond;
	int start = -1;
	int default_index = -1;
	int i;

	if (!ctx) return -1;
	if (0 != keyword_eval_child(ctx, 0, cond)) return 1;
	for (i = 1; i < ctx->node_child_count(); ++i)
	{
		const char *kind = ctx->node_child_kind(i);
		if (0 == strcmp(kind, "Default"))
		{
			default_index = i;
		}
		else if (0 == strcmp(kind, "Case"))
		{
			void *case_node = ctx->node_child(i);
			Cvalue case_v;
			if (ctx->node_child_count(case_node) < 1) continue;
			if (0 != ctx->eval(ctx->node_child(case_node, 0), case_v)) return 1;
			if (case_v.as_int() == cond.as_int() && case_v.type_name() == cond.type_name())
			{
				start = i;
				break;
			}
		}
	}
	if (start < 0) start = default_index;
	if (start < 0)
	{
		this->result = Cvalue::make_none();
		ctx->result = this->result;
		return 0;
	}
	for (i = start; i < ctx->node_child_count(); ++i)
	{
		const char *kind = ctx->node_child_kind(i);
		void *case_node = ctx->node_child(i);
		int first = 0;
		int j;
		int count;
		if (0 != strcmp(kind, "Case") && 0 != strcmp(kind, "Default")) continue;
		if (0 == strcmp(kind, "Case")) first = 1;
		count = ctx->node_child_count(case_node);
		for (j = first; j < count; ++j)
		{
			if (0 != ctx->exec(ctx->node_child(case_node, j))) return 1;
			if (ctx->control == ControlFlow::break_)
			{
				ctx->reset_control();
				this->result = Cvalue::make_none();
				ctx->result = this->result;
				return 0;
			}
			if (ctx->control != ControlFlow::none)
			{
				this->result = Cvalue::make_none();
				ctx->result = this->result;
				return 0;
			}
		}
	}
	this->result = Cvalue::make_none();
	ctx->result = this->result;
	return 0;
}
