#ifndef KEYWORD_H
#define KEYWORD_H

#include "object/object.h"
#include "keyword_value.h"

namespace n_keyword {
	class Ccontext;
}

namespace n_keyword {

	//KeywordKind: the semantic role of a keyword object. Resolution is lazy
	//(alias -> table) so a word class only declares name/alias, then execute()
	//dispatches to its category helper in this package.
	enum class KeywordKind
	{
		unknown = 0,
		if_,
		else_,
		elif_,
		while_,
		for_,
		do_,
		switch_,
		case_,
		default_,
		break_,
		continue_,
		return_,
		pass_,
		type_,
		function_,
		literal_,
		modifier_,
		class_,
		enum_,
		typedef_,
		namespace_,
		try_,
		except_,
		finally_,
		raise_,
		assert_,
		with_,
		yield_,
		lambda_,
		del_,
		import_,
		global_,
		nonlocal_,
		and_,
		or_,
		not_,
		in_,
		is_,
		sizeof_,
		new_,
		delete_,
		goto_,
		gap_,
	};

	//Ckeyword: executable keyword base. Every class in src/keywords derives this,
	//so a keyword can be handed a context and return an independent result:
	//  ctx->eval(child) / ctx->exec(child) recursively walk the code tree;
	//  this->result stores the value produced by this keyword occurrence;
	//  this->status / exec_count expose the outcome for trace and tests.
	class Ckeyword : public Object
	{
	public:
		KeywordKind kind;
		n_keyword::Cvalue result;
		int status;
		int exec_count;
	public:
		Ckeyword();
		~Ckeyword();
		int my_init(void *p = nullptr);
		int set_word(const char *word);
		KeywordKind resolve_kind();
		//Round 056: keep base overloads visible (fixes B7)
		using Object::execute;
		virtual int execute(n_keyword::Ccontext *ctx);
		int reset_result();
		size_t my_size() { return sizeof(Ckeyword); }
	};

	//alias -> KeywordKind; unknown words are reported as gaps, never faked.
	KeywordKind keyword_kind_of(const char *word);

	//category entry points called by each keyword class' own execute().
	//The bodies live in keyword.cpp (shared helpers); this keeps one translation
	//unit per word class while all semantics stay in src/keywords.
	int keyword_exec_if(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_while(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_for(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_do(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_switch(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_return(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_break(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_continue(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_pass(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_type(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_function(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_literal(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_modifier(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_class(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_enum(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_typedef(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_assert(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_raise(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_goto(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_noop(Ckeyword *kw, Ccontext *ctx);
	int keyword_exec_gap(Ckeyword *kw, Ccontext *ctx);
	int keyword_eval_child(Ccontext *ctx, int index, Cvalue &out);
	int keyword_exec_child(Ccontext *ctx, int index);

}

using namespace n_keyword;

#endif
