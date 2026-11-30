#ifndef KEYWORD_H
#define KEYWORD_H

#include "object/object.h"
#include "runtime/value.h"

namespace n_runtime {
	class Ccontext;
}

namespace n_keyword {

	//KeywordKind: the semantic role of a keyword object. Resolution is lazy
	//(alias -> table) so the 261 word classes only need to declare name/alias.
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
		n_runtime::Cvalue result;
		int status;
		int exec_count;
	public:
		Ckeyword();
		~Ckeyword();
		int my_init(void *p = nullptr);
		int set_word(const char *word);
		KeywordKind resolve_kind();
		int execute(n_runtime::Ccontext *ctx);
		int reset_result();
		size_t my_size() { return sizeof(Ckeyword); }
	};

	//alias -> KeywordKind; unknown words are reported as gaps, never faked.
	KeywordKind keyword_kind_of(const char *word);

}

using namespace n_keyword;

#endif
