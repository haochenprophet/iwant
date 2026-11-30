#include "for.h"
#include "keyword_context.h"
int Cfor::my_init(void *p)
{
	this->name = "Cfor";
	this->alias = "for";
	return 0;
}

Cfor::Cfor()
{
	this->my_init();
}

int Cfor::execute(n_keyword::Ccontext *ctx)
{
	long long loops = 0;

	if (!ctx) return -1;
	if (0 == strcmp(ctx->node_kind(), "ForIn"))
	{
		Cvalue iterable;
		std::string var = ctx->node_value();
		size_t i;
		if (0 != keyword_eval_child(ctx, 0, iterable)) return 1;
		if (iterable.kind != ValueKind::array && iterable.kind != ValueKind::string)
			return ctx->error("for-in expects array or string");
		for (i = 0; i < iterable.size() && !ctx->stopped(); ++i)
		{
			Cvalue item = (iterable.kind == ValueKind::string)
				? Cvalue::make_string(std::string(1, iterable.s[i]))
				: iterable.items[i];
			ctx->declare(var, item);
			if (0 != keyword_exec_child(ctx, 1)) return 1;
			++loops;
			if (ctx->control == ControlFlow::break_)
			{
				ctx->reset_control();
				break;
			}
			if (ctx->control == ControlFlow::continue_) ctx->reset_control();
		}
		this->result = Cvalue::make_int(loops);
		ctx->result = this->result;
		return 0;
	}
	if (0 != keyword_exec_child(ctx, 0)) return 1;
	this->result = Cvalue::make_none();
	while (!ctx->stopped())
	{
		Cvalue cond;
		if (0 != keyword_eval_child(ctx, 1, cond)) return 1;
		if (cond.kind != ValueKind::none && !cond.as_bool()) break;
		if (0 != keyword_exec_child(ctx, 3)) return 1;
		++loops;
		if (ctx->control == ControlFlow::break_)
		{
			ctx->reset_control();
			break;
		}
		if (ctx->control == ControlFlow::continue_) ctx->reset_control();
		if (ctx->stopped()) break;
		if (0 != keyword_exec_child(ctx, 2)) return 1;
		if (loops > 1000000) return ctx->error("loop budget exceeded");
	}
	this->result = Cvalue::make_int(loops);
	ctx->result = this->result;
	return 0;
}
