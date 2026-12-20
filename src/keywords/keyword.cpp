#include "keyword.h"
#include "keyword_context.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace n_keyword {

	//-------------- word classification --------------

	static bool in_words(const char *word, const char *const *table)
	{
		int i;

		if (!word) return false;
		for (i = 0; table[i]; ++i)
		{
			if (0 == strcmp(word, table[i])) return true;
		}
		return false;
	}

	static const char *const type_words[] =
	{
		"void", "bool", "boolean", "char", "short", "int", "long", "float", "double",
		"unsigned", "signed", "auto", "wchar_t", "char16_t", "char32_t", "size_t",
		"byte", "string", "String", "array", "var", "let", "Object",
		"int8_t", "int16_t", "int32_t", "int64_t",
		"uint8_t", "uint16_t", "uint32_t", "uint64_t",
		"_Bool", "_Complex", "_Imaginary", "_BitInt", "_Decimal32", "_Decimal64", "_Decimal128",
		"char8_t", "decimal", "sbyte", "uint", "ulong", "ushort",
		"number", "any", "unknown", "never", "bigint", "symbol", "object", "type", "dynamic",
		"Any",
		"AnyObject",
		"BOOL",
		"Class",
		"Function",
		"IMP",
		"Never",
		"Protocol",
		"SEL",
		"Type",
		"Void",
		"id",
		"instancetype",
		nullptr
	};

	static const char *const modifier_words[] =
	{
		"const", "static", "extern", "register", "volatile", "mutable", "inline",
		"virtual", "explicit", "friend", "public", "private", "protected", "override",
		"final", "constexpr", "consteval", "constinit", "thread_local",
		"using", "template", "typename", "decltype", "noexcept", "abstract", "sealed",
		"readonly", "async", "await", "export", "alignas", "alignof", "asm",
		"atomic_cancel", "atomic_commit", "atomic_noexcept", "concept", "requires",
		"const_cast", "dynamic_cast", "reinterpret_cast", "static_cast", "typeid",
		"bitand", "bitor", "compl", "not_eq", "or_eq", "xor", "xor_eq",
		"native", "naked", "initonly", "selectany", "nothrow", "novtable", "deprecated",
		"dllexport", "dllimport", "property", "event", "delegate", "gcnew", "pin",
		"interior_ptr", "multiple_inheritance", "single_inheritance", "virtual_inheritance",
		"sealed", "abstract", "strictfp", "synchronized", "transient", "native",
		"final", "package", "module", "use", "include", "require", "require_once",
		"include_once", "using_declaration", "using_directive", "friend_as",
		"add", "alias", "ascending", "asserts", "base", "become", "box", "by",
		"chan", "checked", "co_await", "co_return", "co_yield", "constructor",
		"crate", "debugger", "defer", "descending", "dyn", "equals", "exports",
		"fallthrough", "file", "fixed", "get", "go", "group", "impl", "implicit",
		"infer", "init", "internal", "into", "join", "keyof", "lock", "loop",
		"macro", "map", "match", "mod", "move", "mut", "non-sealed", "of", "on",
		"open", "opens", "operator", "orderby", "out", "params", "partial",
		"permits", "priv", "provides", "pub", "range", "ref", "remove", "required",
		"restrict", "satisfies", "scoped", "select", "set", "stackalloc", "to",
		"transitive", "typeof", "typeof_unqual", "unchecked", "unique", "unmanaged",
		"unsafe", "unsized", "uses", "value", "when", "where",
		"!in",
		"!is",
		"#available",
		"#file",
		"#fileID",
		"#filePath",
		"#function",
		"#line",
		"#selector",
		"#sourceLocation",
		"@autoreleasepool",
		"@available",
		"@catch",
		"@class",
		"@compatibility_alias",
		"@defs",
		"@dynamic",
		"@encode",
		"@end",
		"@finally",
		"@implementation",
		"@import",
		"@interface",
		"@optional",
		"@package",
		"@private",
		"@property",
		"@protected",
		"@protocol",
		"@public",
		"@required",
		"@selector",
		"@synchronized",
		"@synthesize",
		"@throw",
		"@try",
		"BEGIN",
		"CHECK",
		"CORE",
		"END",
		"INIT",
		"UNITCHECK",
		"_ENV",
		"_Nonnull",
		"_Nullable",
		"__DATA__",
		"__ENCODING__",
		"__END__",
		"__PACKAGE__",
		"__SUB__",
		"__attribute__",
		"__autoreleasing",
		"__block",
		"__bridge",
		"__bridge_retained",
		"__bridge_transfer",
		"__callee__",
		"__contravariant",
		"__covariant",
		"__dir__",
		"__kindof",
		"__method__",
		"__strong",
		"__unsafe_unretained",
		"__weak",
		"_cmd",
		"actor",
		"actual",
		"annotation",
		"as?",
		"assign",
		"associatedtype",
		"atomic",
		"autoreleasing",
		"begin",
		"bg",
		"bind",
		"borrowing",
		"builtin",
		"bycopy",
		"byref",
		"caller",
		"cd",
		"classdef",
		"cmp",
		"command",
		"companion",
		"compgen",
		"complete",
		"compopt",
		"consuming",
		"context",
		"convenience",
		"coproc",
		"copy",
		"covariant",
		"crossinline",
		"data",
		"deferred",
		"defined?",
		"deinit",
		"derives",
		"didSet",
		"dirs",
		"disown",
		"distributed",
		"done",
		"elsif",
		"enable",
		"ensure",
		"esac",
		"exec",
		"expect",
		"extension",
		"external",
		"factory",
		"fc",
		"fg",
		"fi",
		"field",
		"fileprivate",
		"forSome",
		"fun",
		"getopts",
		"getter",
		"given",
		"guard",
		"hash",
		"help",
		"hide",
		"history",
		"indirect",
		"infix",
		"inner",
		"inout",
		"isolated",
		"it",
		"jobs",
		"kill",
		"last",
		"late",
		"lateinit",
		"lazy",
		"left",
		"library",
		"local",
		"logout",
		"m",
		"mapfile",
		"mixin",
		"mutating",
		"my",
		"ne",
		"next",
		"no",
		"noinline",
		"nonatomic",
		"nonisolated",
		"nonmutating",
		"nonnull",
		"nullable",
		"oneway",
		"opaque",
		"optional",
		"otherwise",
		"our",
		"param",
		"parfor",
		"part",
		"persistent",
		"popd",
		"postfix",
		"precedence",
		"precedencegroup",
		"prefix",
		"protocol",
		"pushd",
		"pwd",
		"q",
		"qq",
		"qr",
		"qw",
		"qx",
		"read",
		"readwrite",
		"receiver",
		"redo",
		"reified",
		"repeat",
		"rescue",
		"retain",
		"rethrow",
		"rethrows",
		"retry",
		"right",
		"s",
		"sending",
		"setparam",
		"setter",
		"shift",
		"shopt",
		"show",
		"some",
		"source",
		"spmd",
		"state",
		"strong",
		"sub",
		"subscript",
		"suspend",
		"sync",
		"tailrec",
		"test",
		"then",
		"time",
		"times",
		"tr",
		"transparent",
		"trap",
		"typealias",
		"typeset",
		"ulimit",
		"umask",
		"unalias",
		"undef",
		"unless",
		"unowned",
		"unsafe_unretained",
		"until",
		"val",
		"vararg",
		"wait",
		"weak",
		"willSet",
		"x",
		"y",
		nullptr
	};

	static const char *const control_words[] =
	{
		"if", "else", "elif", "while", "for", "do", "switch", "case", "default",
		"break", "continue", "return", "pass", "goto", nullptr
	};

	static const char *const literal_words[] =
	{
		"true", "false", "nullptr", "none", "null", "NULL", "True", "False", "None",
		"Infinity", "NaN", "arguments", "undefined", "iota", "nil", "self", "Self",
		"FALSE",
		"Inf",
		"NA",
		"NA_character_",
		"NA_complex_",
		"NA_integer_",
		"NA_real_",
		"NO",
		"Nil",
		"TRUE",
		"YES",
		nullptr
	};

	static const char *const python_words[] =
	{
		"def", "lambda", "try", "except", "finally", "raise", "assert", "with",
		"yield", "del", "import", "from", "global", "nonlocal", "and", "or",
		"not", "in", "is", "async", "await", "match", "class", nullptr
	};

	KeywordKind keyword_kind_of(const char *word)
	{
		if (!word) return KeywordKind::gap_;
		if (in_words(word, type_words)) return KeywordKind::type_;
		if (0 == strncmp(word, "__", 2) || 0 == strncmp(word, "_", 1)) return KeywordKind::modifier_;
		if (0 == strcmp(word, "typedef")) return KeywordKind::typedef_;
		if (in_words(word, modifier_words)) return KeywordKind::modifier_;
		if (in_words(word, literal_words)) return KeywordKind::literal_;
		if (0 == strcmp(word, "assert") || 0 == strcmp(word, "static_assert")) return KeywordKind::assert_;
		if (0 == strcmp(word, "throw") || 0 == strcmp(word, "raise")) return KeywordKind::raise_;
		if (0 == strcmp(word, "catch") || 0 == strcmp(word, "except")) return KeywordKind::except_;
		if (0 == strcmp(word, "foreach") || 0 == strcmp(word, "for_each_in")) return KeywordKind::for_;
		if (0 == strcmp(word, "function") || 0 == strcmp(word, "eval") ||
			0 == strcmp(word, "isset") || 0 == strcmp(word, "empty") ||
			0 == strcmp(word, "unset")) return KeywordKind::function_;
		if (0 == strcmp(word, "print") || 0 == strcmp(word, "echo") ||
			0 == strcmp(word, "printf") || 0 == strcmp(word, "say")) return KeywordKind::function_;
		if (0 == strcmp(word, "die") || 0 == strcmp(word, "exit") ||
			0 == strcmp(word, "fn") || 0 == strcmp(word, "func") ||
			0 == strcmp(word, "nameof")) return KeywordKind::function_;
		if (0 == strcmp(word, "elseif")) return KeywordKind::elif_;
		if (0 == strcmp(word, "enum_class") || 0 == strcmp(word, "enum_struct")) return KeywordKind::enum_;
		if (0 == strcmp(word, "interface_class") || 0 == strcmp(word, "interface_struct") ||
			0 == strcmp(word, "ref_class") || 0 == strcmp(word, "ref_struct") ||
			0 == strcmp(word, "value_class") || 0 == strcmp(word, "value_struct")) return KeywordKind::class_;
		if (0 == strcmp(word, "this") || 0 == strcmp(word, "super")) return KeywordKind::literal_;
		if (0 == strcmp(word, "extends") || 0 == strcmp(word, "implements") ||
			0 == strcmp(word, "insteadof") || 0 == strcmp(word, "as") ||
			0 == strcmp(word, "throws") || 0 == strcmp(word, "noreturn") ||
			0 == strcmp(word, "safecast") || 0 == strcmp(word, "generic") ||
			0 == strcmp(word, "expressions") || 0 == strcmp(word, "uuid") ||
			0 == strcmp(word, "price") || 0 == strcmp(word, "schedule") ||
			0 == strcmp(word, "thread") || 0 == strcmp(word, "list") ||
			0 == strcmp(word, "literal") || 0 == strcmp(word, "xml") ||
			0 == strcmp(word, "callable") || 0 == strcmp(word, "clone") ||
			0 == strcmp(word, "declare") || 0 == strcmp(word, "new_noinline") ||
			0 == strcmp(word, "and_eq") || 0 == strcmp(word, "or_eq") ||
			0 == strcmp(word, "xor_eq")) return KeywordKind::modifier_;
		if (in_words(word, literal_words)) return KeywordKind::literal_;
		if (0 == strcmp(word, "def")) return KeywordKind::function_;
		if (0 == strcmp(word, "if")) return KeywordKind::if_;
		if (0 == strcmp(word, "else")) return KeywordKind::else_;
		if (0 == strcmp(word, "elif")) return KeywordKind::elif_;
		if (0 == strcmp(word, "while")) return KeywordKind::while_;
		if (0 == strcmp(word, "for")) return KeywordKind::for_;
		if (0 == strcmp(word, "do")) return KeywordKind::do_;
		if (0 == strcmp(word, "switch")) return KeywordKind::switch_;
		if (0 == strcmp(word, "case")) return KeywordKind::case_;
		if (0 == strcmp(word, "default")) return KeywordKind::default_;
		if (0 == strcmp(word, "break")) return KeywordKind::break_;
		if (0 == strcmp(word, "continue")) return KeywordKind::continue_;
		if (0 == strcmp(word, "return")) return KeywordKind::return_;
		if (0 == strcmp(word, "pass")) return KeywordKind::pass_;
		if (0 == strcmp(word, "class") || 0 == strcmp(word, "struct") ||
			0 == strcmp(word, "union") || 0 == strcmp(word, "interface") ||
			0 == strcmp(word, "trait") || 0 == strcmp(word, "record")) return KeywordKind::class_;
		if (0 == strcmp(word, "enum")) return KeywordKind::enum_;
		if (0 == strcmp(word, "namespace")) return KeywordKind::namespace_;
		if (0 == strcmp(word, "try")) return KeywordKind::try_;
		if (0 == strcmp(word, "except")) return KeywordKind::except_;
		if (0 == strcmp(word, "finally")) return KeywordKind::finally_;
		if (0 == strcmp(word, "raise")) return KeywordKind::raise_;
		if (0 == strcmp(word, "assert")) return KeywordKind::assert_;
		if (0 == strcmp(word, "with")) return KeywordKind::with_;
		if (0 == strcmp(word, "yield")) return KeywordKind::yield_;
		if (0 == strcmp(word, "lambda")) return KeywordKind::lambda_;
		if (0 == strcmp(word, "del")) return KeywordKind::del_;
		if (0 == strcmp(word, "import")) return KeywordKind::import_;
		if (0 == strcmp(word, "from")) return KeywordKind::import_;
		if (0 == strcmp(word, "global")) return KeywordKind::global_;
		if (0 == strcmp(word, "nonlocal")) return KeywordKind::nonlocal_;
		if (0 == strcmp(word, "and")) return KeywordKind::and_;
		if (0 == strcmp(word, "or")) return KeywordKind::or_;
		if (0 == strcmp(word, "not")) return KeywordKind::not_;
		if (0 == strcmp(word, "in")) return KeywordKind::in_;
		if (0 == strcmp(word, "is")) return KeywordKind::is_;
		if (0 == strcmp(word, "sizeof")) return KeywordKind::sizeof_;
		if (0 == strcmp(word, "goto")) return KeywordKind::goto_;
		if (0 == strcmp(word, "instanceof")) return KeywordKind::is_;
		if (0 == strcmp(word, "#if") || 0 == strcmp(word, "#ifndef") ||
			0 == strcmp(word, "#endif")) return KeywordKind::modifier_;
		if (0 == strcmp(word, "end") || 0 == strcmp(word, "enddeclare") ||
			0 == strcmp(word, "endfor") || 0 == strcmp(word, "endforeach") ||
			0 == strcmp(word, "endif") || 0 == strcmp(word, "endswitch") ||
			0 == strcmp(word, "endwhile")) return KeywordKind::modifier_;
		if (0 == strcmp(word, "new")) return KeywordKind::new_;
		if (0 == strcmp(word, "delete")) return KeywordKind::delete_;
		if (in_words(word, python_words)) return KeywordKind::gap_;
		if (in_words(word, control_words)) return KeywordKind::gap_;
		return KeywordKind::gap_;
	}

	//-------------- word / node helpers --------------

	static std::vector<std::string> split_words(const char *text)
	{
		std::vector<std::string> out;
		std::string cur;
		const char *p = text;

		if (!p) return out;
		while (*p)
		{
			if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
			{
				if (!cur.empty()) { out.push_back(cur); cur.clear(); }
			}
			else
			{
				cur += *p;
			}
			++p;
		}
		if (!cur.empty()) out.push_back(cur);
		return out;
	}

	static std::string strip_name_markers(const std::string &w)
	{
		size_t i = 0;

		while (i < w.size() && (w[i] == '*' || w[i] == '&')) ++i;
		return w.substr(i);
	}

	static std::string type_text(const std::vector<std::string> &w, size_t name_index)
	{
		std::string t;
		size_t i;

		for (i = 0; i < name_index; ++i)
		{
			if (!t.empty()) t += " ";
			t += w[i];
		}
		return t;
	}

	static Cvalue default_value(const std::string &type)
	{
		if (type.find("bool") != std::string::npos) return Cvalue::make_bool(false);
		if (type.find("float") != std::string::npos || type.find("double") != std::string::npos)
			return Cvalue::make_real(0.0);
		if (type.find("char") != std::string::npos || type.find("string") != std::string::npos ||
			type.find("String") != std::string::npos)
			return Cvalue::make_string("");
		if (type.find("void") != std::string::npos) return Cvalue::make_none();
		return Cvalue::make_int(0);
	}

	static std::string bare_type(const std::string &type)
	{
		std::string t = type;
		while (!t.empty() && (t[t.size() - 1] == '*' || t[t.size() - 1] == '&' || t[t.size() - 1] == ' '))
			t.erase(t.size() - 1);
		return t;
	}

	static Cvalue convert_value(const Cvalue &v, const std::string &type)
	{
		if (type.find("bool") != std::string::npos) return Cvalue::make_bool(v.as_bool());
		if (type.find("float") != std::string::npos || type.find("double") != std::string::npos)
			return Cvalue::make_real(v.as_real());
		if (type.find("char") != std::string::npos || type.find("string") != std::string::npos ||
			type.find("String") != std::string::npos)
			return Cvalue::make_string(v.as_string());
		if (type.find("void") != std::string::npos) return Cvalue::make_none();
		return Cvalue::make_int(v.as_int());
	}

	static int eval_child(n_keyword::Ccontext *ctx, int index, Cvalue &out)
	{
		void *node;

		if (!ctx || index < 0 || index >= ctx->node_child_count())
		{
			out = Cvalue::make_none();
			return 0;
		}
		node = ctx->node_child(index);
		if (!node)
		{
			out = Cvalue::make_none();
			return 0;
		}
		return ctx->eval(node, out);
	}

	static int exec_child(n_keyword::Ccontext *ctx, int index)
	{
		void *node;

		if (!ctx || index < 0 || index >= ctx->node_child_count()) return 0;
		node = ctx->node_child(index);
		if (!node) return 0;
		return ctx->exec(node);
	}

	//-------------- declaration / function --------------

	static int exec_var_decl(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		std::vector<std::string> w = split_words(ctx->node_value());
		std::string name;
		std::string type;
		Cvalue value;
		int kid_count = ctx->node_child_count();

		if (w.size() < 2) return ctx->gap(ctx->node_value());
		name = strip_name_markers(w[w.size() - 1]);
		type = type_text(w, w.size() - 1);
		if (name.empty()) return ctx->gap(ctx->node_value());

		if (type.find('&') != std::string::npos && kid_count > 0 &&
			0 == strcmp(ctx->node_child_kind(0), "Ident"))
		{
			value = Cvalue::make_reference(ctx->node_child_value(0));
			if (0 != ctx->declare(name, value)) return ctx->error("declare failed: " + name);
			kw->result = value;
			ctx->result = value;
			return 0;
		}

		if (kid_count > 0 && 0 == strcmp(ctx->node_child_kind(0), "ArraySize"))
		{
			Cvalue size_v;
			long long n;
			if (0 != eval_child(ctx, 0, size_v)) return 1;
			n = size_v.as_int();
			if (n < 0 || n > 1000000) return ctx->error("array size out of range");
			value = Cvalue::make_array();
			value.items.resize((size_t)n, default_value(type));
		}
		else if (kid_count > 0)
		{
			if (0 != eval_child(ctx, 0, value)) return 1;
			if (!ctx->has_class(bare_type(type)) && value.kind != ValueKind::pointer &&
				value.kind != ValueKind::function && type.find('*') == std::string::npos)
				value = convert_value(value, type);
		}
		else
		{
			if (ctx->has_class(type)) value = ctx->make_object(type);
			else value = default_value(type);
		}
		if (0 != ctx->declare(name, value)) return ctx->error("declare failed: " + name);
		kw->result = value;
		ctx->result = value;
		return 0;
	}

	static int exec_function_decl(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		std::vector<std::string> w = split_words(ctx->node_value());
		std::vector<std::string> params;
		std::vector<void*> defaults;//Round 082: default AST per parameter
		std::string name;
		void *body = nullptr;
		int i;
		int count = ctx->node_child_count();

		if (w.empty()) return ctx->gap(ctx->node_value());
		name = w[w.size() - 1];
		if (0 == strcmp(w[0].c_str(), "def")) name = (w.size() > 1) ? w[1] : name;
		for (i = 0; i < count; ++i)
		{
			if (0 == strcmp(ctx->node_child_kind(i), "Param"))
			{
				std::vector<std::string> p = split_words(ctx->node_child_value(i));
				void *param = ctx->node_child(i);
				if (!p.empty())
				{
					params.push_back(strip_name_markers(p[p.size() - 1]));
					defaults.push_back((ctx->node_child_count(param) > 0) ? ctx->node_child(param, 0) : nullptr);
				}
			}
			else
			{
				body = ctx->node_child(i);
			}
		}
		if (name.empty()) return ctx->gap(ctx->node_value());
		if (!body)
		{
			//prototype only: keep a declaration record with no body
			kw->result = Cvalue::make_string("prototype " + name);
			return 0;
		}
		if (0 != ctx->define_function(name, params, defaults, body)) return ctx->error("define failed: " + name);
		kw->result = Cvalue::make_string("function " + name);
		ctx->result = kw->result;
		return 0;
	}

	static void register_class_members(n_keyword::Ccontext *ctx, const std::string &name, void *node)
	{
		int count = ctx->node_child_count(node);
		int i;

		for (i = 0; i < count; ++i)
		{
			const char *kind = ctx->node_child_kind(node, i);
			if (0 == strcmp(kind, "Block"))
			{
				register_class_members(ctx, name, ctx->node_child(node, i));
			}
			else if (0 == strcmp(kind, "Base"))
			{
				ctx->inherit_class(name, ctx->node_child_value(node, i));
			}
			else if (0 == strcmp(kind, "VarDecl"))
			{
				std::vector<std::string> fw = split_words(ctx->node_child_value(node, i));
				if (fw.size() < 2) continue;
				ctx->add_class_field(name, strip_name_markers(fw[fw.size() - 1]),
					type_text(fw, fw.size() - 1));
			}
			else if (0 == strcmp(kind, "FunctionDecl"))
			{
				void *method_node = ctx->node_child(node, i);
				std::vector<std::string> mw = split_words(ctx->node_child_value(node, i));
				std::vector<std::string> params;
				int j;
				void *body = nullptr;
				if (mw.size() < 2) continue;
				for (j = 0; j < ctx->node_child_count(method_node); ++j)
				{
					if (0 == strcmp(ctx->node_child_kind(method_node, j), "Param"))
					{
						std::vector<std::string> pw = split_words(ctx->node_child_value(method_node, j));
						if (!pw.empty()) params.push_back(strip_name_markers(pw[pw.size() - 1]));
					}
					else if (0 == strcmp(ctx->node_child_kind(method_node, j), "Block"))
						body = ctx->node_child(method_node, j);
				}
				if (body) ctx->add_class_method(name, mw[mw.size() - 1], params, body);
			}
		}
	}

	static int exec_class_decl(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		std::vector<std::string> w = split_words(ctx->node_value());
		std::string name;

		if (!w.empty()) name = w[w.size() - 1];
		if (!name.empty()) ctx->define_class(name);
		if (!name.empty()) register_class_members(ctx, name, ctx->current);
		kw->result = Cvalue::make_string("class " + name);
		ctx->result = kw->result;
		return 0;
	}

	static int exec_enum_decl(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		long long next = 0;
		int i;
		int count = ctx->node_child_count();

		for (i = 0; i < count; ++i)
		{
			if (0 == strcmp(ctx->node_child_kind(i), "EnumItem"))
			{
				std::string name = ctx->node_child_value(i);
				if (!name.empty())
				{
					ctx->declare(name, Cvalue::make_int(next));
					++next;
				}
			}
		}
		kw->result = Cvalue::make_int(next);
		ctx->result = kw->result;
		return 0;
	}

	//-------------- control flow --------------

	static int exec_if(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		Cvalue cond;

		if (0 != eval_child(ctx, 0, cond)) return 1;
		if (cond.as_bool())
		{
			if (0 != exec_child(ctx, 1)) return 1;
			kw->result = Cvalue::make_bool(true);
		}
		else if (ctx->node_child_count() > 2)
		{
			if (0 != exec_child(ctx, 2)) return 1;
			kw->result = Cvalue::make_bool(false);
		}
		else
		{
			kw->result = Cvalue::make_bool(false);
		}
		return 0;
	}

	static int exec_while(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		long long loops = 0;

		kw->result = Cvalue::make_none();
		while (!ctx->stopped())
		{
			Cvalue cond;
			if (0 != eval_child(ctx, 0, cond)) return 1;
			if (!cond.as_bool()) break;
			if (0 != exec_child(ctx, 1)) return 1;
			++loops;
			if (ctx->control == n_keyword::ControlFlow::break_)
			{
				ctx->reset_control();
				break;
			}
			if (ctx->control == n_keyword::ControlFlow::continue_)
			{
				ctx->reset_control();
				continue;
			}
			if (ctx->stopped()) break;
			if (loops > 1000000) return ctx->error("loop budget exceeded");
		}
		kw->result = Cvalue::make_int(loops);
		return 0;
	}

	static int exec_for_in(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		Cvalue iterable;
		std::string var = ctx->node_value();
		long long loops = 0;
		size_t i;

		if (0 != eval_child(ctx, 0, iterable)) return 1;
		if (iterable.kind != n_keyword::ValueKind::array &&
			iterable.kind != n_keyword::ValueKind::string)
			return ctx->error("for-in expects array or string");
		for (i = 0; i < iterable.size() && !ctx->stopped(); ++i)
		{
			Cvalue item = (iterable.kind == n_keyword::ValueKind::string)
				? Cvalue::make_string(std::string(1, iterable.s[i]))
				: iterable.items[i];
			ctx->declare(var, item);
			if (0 != exec_child(ctx, 1)) return 1;
			++loops;
			if (ctx->control == n_keyword::ControlFlow::break_)
			{
				ctx->reset_control();
				break;
			}
			if (ctx->control == n_keyword::ControlFlow::continue_)
			{
				ctx->reset_control();
				continue;
			}
		}
		kw->result = Cvalue::make_int(loops);
		return 0;
	}

	static int exec_for(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		long long loops = 0;

		if (0 == strcmp(ctx->node_kind(), "ForIn")) return exec_for_in(ctx, kw);
		if (0 != exec_child(ctx, 0)) return 1;//init
		kw->result = Cvalue::make_none();
		while (!ctx->stopped())
		{
			Cvalue cond;
			if (0 != eval_child(ctx, 1, cond)) return 1;
			if (cond.kind != n_keyword::ValueKind::none && !cond.as_bool()) break;
			if (0 != exec_child(ctx, 3)) return 1;//body
			++loops;
			if (ctx->control == n_keyword::ControlFlow::break_)
			{
				ctx->reset_control();
				break;
			}
			if (ctx->control == n_keyword::ControlFlow::continue_)
			{
				ctx->reset_control();
			}
			if (ctx->stopped()) break;
			if (0 != exec_child(ctx, 2)) return 1;//step
			if (loops > 1000000) return ctx->error("loop budget exceeded");
		}
		kw->result = Cvalue::make_int(loops);
		return 0;
	}

	static int exec_do(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		long long loops = 0;

		kw->result = Cvalue::make_none();
		do
		{
			Cvalue cond;
			if (0 != exec_child(ctx, 0)) return 1;
			++loops;
			if (ctx->control == n_keyword::ControlFlow::break_)
			{
				ctx->reset_control();
				break;
			}
			if (ctx->control == n_keyword::ControlFlow::continue_)
			{
				ctx->reset_control();
			}
			if (ctx->stopped()) break;
			if (0 != eval_child(ctx, 1, cond)) return 1;
			if (!cond.as_bool()) break;
			if (loops > 1000000) return ctx->error("loop budget exceeded");
		} while (true);
		kw->result = Cvalue::make_int(loops);
		return 0;
	}

	static int exec_switch(n_keyword::Ccontext *ctx, Ckeyword *kw)
	{
		Cvalue cond;
		int start = -1;
		int default_index = -1;
		int i;

		if (0 != eval_child(ctx, 0, cond)) return 1;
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
		if (start < 0) return 0;
		//fall-through: execute from the matched case to the end, break stops the switch
		for (i = start; i < ctx->node_child_count(); ++i)
		{
			const char *kind = ctx->node_child_kind(i);
			void *case_node = ctx->node_child(i);
			int first = 0;
			int j;
			int count;

			if (0 != strcmp(kind, "Case") && 0 != strcmp(kind, "Default")) continue;
			if (0 == strcmp(kind, "Case")) first = 1;//skip the case value expression
			count = ctx->node_child_count(case_node);
			for (j = first; j < count; ++j)
			{
				if (0 != ctx->exec(ctx->node_child(case_node, j))) return 1;
				if (ctx->control == n_keyword::ControlFlow::break_)
				{
					ctx->reset_control();
					kw->result = Cvalue::make_none();
					return 0;
				}
				if (ctx->control != n_keyword::ControlFlow::none) return 0;
			}
		}
		kw->result = Cvalue::make_none();
		return 0;
	}

	//-------------- public class methods --------------

	int keyword_exec_if(Ckeyword *kw, Ccontext *ctx)
	{
		return exec_if(ctx, kw);
	}

	int keyword_eval_child(Ccontext *ctx, int index, Cvalue &out)
	{
		return eval_child(ctx, index, out);
	}

	int keyword_exec_child(Ccontext *ctx, int index)
	{
		return exec_child(ctx, index);
	}

	int keyword_exec_while(Ckeyword *kw, Ccontext *ctx)
	{
		return exec_while(ctx, kw);
	}

	int keyword_exec_for(Ckeyword *kw, Ccontext *ctx)
	{
		return exec_for(ctx, kw);
	}

	int keyword_exec_do(Ckeyword *kw, Ccontext *ctx)
	{
		return exec_do(ctx, kw);
	}

	int keyword_exec_switch(Ckeyword *kw, Ccontext *ctx)
	{
		return exec_switch(ctx, kw);
	}

	int keyword_exec_return(Ckeyword *kw, Ccontext *ctx)
	{
		Cvalue v;
		int rc = 0;

		if (ctx->node_child_count() > 0)
		{
			rc = eval_child(ctx, 0, v);
			if (0 != rc) return rc;//Round 074: do not mask an evaluation error as a normal return
		}
		else v = Cvalue::make_none();
		ctx->return_value = v;
		ctx->set_control(ControlFlow::return_);
		kw->result = v;
		ctx->result = v;
		return rc;
	}

	int keyword_exec_break(Ckeyword *kw, Ccontext *ctx)
	{
		ctx->set_control(ControlFlow::break_);
		kw->result = Cvalue::make_string("break");
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_continue(Ckeyword *kw, Ccontext *ctx)
	{
		ctx->set_control(ControlFlow::continue_);
		kw->result = Cvalue::make_string("continue");
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_pass(Ckeyword *kw, Ccontext *ctx)
	{
		kw->result = Cvalue::make_none();
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_type(Ckeyword *kw, Ccontext *ctx)
	{
		const char *kind = ctx->node_kind();

		if (0 == strcmp(kind, "FunctionDecl")) return exec_function_decl(ctx, kw);
		if (0 == strcmp(kind, "VarDecl")) return exec_var_decl(ctx, kw);
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_function(Ckeyword *kw, Ccontext *ctx)
	{
		if (0 == strcmp(ctx->node_kind(), "FunctionDecl")) return exec_function_decl(ctx, kw);
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_literal(Ckeyword *kw, Ccontext *ctx)
	{
		if (kw->alias == "true" || kw->alias == "True") kw->result = Cvalue::make_bool(true);
		else if (kw->alias == "false" || kw->alias == "False") kw->result = Cvalue::make_bool(false);
		else kw->result = Cvalue::make_none();
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_modifier(Ckeyword *kw, Ccontext *ctx)
	{
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_noop(Ckeyword *kw, Ccontext *ctx)
	{
		return keyword_exec_modifier(kw, ctx);
	}

	int keyword_exec_class(Ckeyword *kw, Ccontext *ctx)
	{
		if (0 == strcmp(ctx->node_kind(), "ClassDecl")) return exec_class_decl(ctx, kw);
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_enum(Ckeyword *kw, Ccontext *ctx)
	{
		if (0 == strcmp(ctx->node_kind(), "EnumDecl")) return exec_enum_decl(ctx, kw);
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_typedef(Ckeyword *kw, Ccontext *ctx)
	{
		kw->result = Cvalue::make_string(kw->alias);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_assert(Ckeyword *kw, Ccontext *ctx)
	{
		Cvalue cond;

		if (0 != eval_child(ctx, 0, cond)) return 1;
		if (!cond.as_bool())
		{
			kw->result = Cvalue::make_bool(false);
			return ctx->error("assertion failed: " + kw->alias);
		}
		kw->result = Cvalue::make_bool(true);
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_raise(Ckeyword *kw, Ccontext *ctx)
	{
		Cvalue v;

		if (ctx->node_child_count() > 0) eval_child(ctx, 0, v);
		kw->result = v;
		return ctx->error("raise: " + v.as_string());
	}

	int keyword_exec_goto(Ckeyword *kw, Ccontext *ctx)
	{
		ctx->set_goto(ctx->node_value());
		kw->result = Cvalue::make_string(ctx->node_value());
		ctx->result = kw->result;
		return 0;
	}

	int keyword_exec_gap(Ckeyword *kw, Ccontext *ctx)
	{
		kw->result = Cvalue::make_string("gap:" + kw->alias);
		return ctx->gap(kw->alias);
	}

	Ckeyword::Ckeyword()
	{
		this->kind = KeywordKind::unknown;
		this->status = 0;
		this->exec_count = 0;
		this->my_init();
	}

	Ckeyword::~Ckeyword()
	{
	}

	int Ckeyword::my_init(void *p)
	{
		this->name = "Ckeyword";
		this->alias = "keyword";
		return 0;
	}

	int Ckeyword::set_word(const char *word)
	{
		this->alias = word ? word : "";
		this->name = "Ckeyword_";
		this->name += this->alias;
		this->kind = KeywordKind::unknown;
		return 0;
	}

	KeywordKind Ckeyword::resolve_kind()
	{
		if (this->kind == KeywordKind::unknown)
		{
			this->kind = keyword_kind_of(this->alias.c_str());
		}
		return this->kind;
	}

	int Ckeyword::reset_result()
	{
		this->result = Cvalue::make_none();
		this->status = 0;
		return 0;
	}

	int Ckeyword::execute(n_keyword::Ccontext *ctx)
	{
		const char *node_kind;
		int rc = 0;

		if (!ctx) return -1;
		this->resolve_kind();
		++this->exec_count;
		this->result = Cvalue::make_none();
		node_kind = ctx->node_kind();
		if (0 != ctx->tick()) { this->status = 1; return 1; }

		switch (this->kind)
		{
		case KeywordKind::if_:
			rc = exec_if(ctx, this);
			break;
		case KeywordKind::while_:
			rc = exec_while(ctx, this);
			break;
		case KeywordKind::for_:
			rc = exec_for(ctx, this);
			break;
		case KeywordKind::do_:
			rc = exec_do(ctx, this);
			break;
		case KeywordKind::switch_:
			rc = exec_switch(ctx, this);
			break;
		case KeywordKind::return_:
			{
				Cvalue v;
				if (ctx->node_child_count() > 0) rc = eval_child(ctx, 0, v);
				else v = Cvalue::make_none();
				ctx->return_value = v;
				ctx->set_control(n_keyword::ControlFlow::return_);
				this->result = v;
			}
			break;
		case KeywordKind::break_:
			ctx->set_control(n_keyword::ControlFlow::break_);
			this->result = Cvalue::make_string("break");
			break;
		case KeywordKind::continue_:
			ctx->set_control(n_keyword::ControlFlow::continue_);
			this->result = Cvalue::make_string("continue");
			break;
		case KeywordKind::pass_:
			this->result = Cvalue::make_none();
			break;
		case KeywordKind::type_:
			if (0 == strcmp(node_kind, "FunctionDecl")) rc = exec_function_decl(ctx, this);
			else if (0 == strcmp(node_kind, "VarDecl")) rc = exec_var_decl(ctx, this);
			else this->result = Cvalue::make_string(this->alias);
			break;
		case KeywordKind::function_:
			if (0 == strcmp(node_kind, "FunctionDecl")) rc = exec_function_decl(ctx, this);
			else this->result = Cvalue::make_string(this->alias);
			break;
		case KeywordKind::literal_:
			if (this->alias == "true" || this->alias == "True") this->result = Cvalue::make_bool(true);
			else if (this->alias == "false" || this->alias == "False") this->result = Cvalue::make_bool(false);
			else this->result = Cvalue::make_none();
			break;
		case KeywordKind::assert_:
			{
				Cvalue cond;
				if (0 != eval_child(ctx, 0, cond)) return 1;
				if (!cond.as_bool())
				{
					this->result = Cvalue::make_bool(false);
					rc = ctx->error("assertion failed: " + this->alias);
					break;
				}
				this->result = Cvalue::make_bool(true);
			}
			break;
		case KeywordKind::raise_:
			{
				Cvalue v;
				if (ctx->node_child_count() > 0) eval_child(ctx, 0, v);
				this->result = v;
				rc = ctx->error("raise: " + v.as_string());
			}
			break;
		case KeywordKind::goto_:
			rc = keyword_exec_goto(this, ctx);
			break;
		case KeywordKind::class_:
			if (0 == strcmp(node_kind, "ClassDecl")) rc = exec_class_decl(ctx, this);
			else this->result = Cvalue::make_string(this->alias);
			break;
		case KeywordKind::enum_:
			if (0 == strcmp(node_kind, "EnumDecl")) rc = exec_enum_decl(ctx, this);
			else this->result = Cvalue::make_string(this->alias);
			break;
		case KeywordKind::typedef_:
		case KeywordKind::modifier_:
		case KeywordKind::else_:
		case KeywordKind::elif_:
		case KeywordKind::case_:
		case KeywordKind::default_:
			this->result = Cvalue::make_string(this->alias);
			break;
		default:
			rc = ctx->gap(this->alias);
			this->result = Cvalue::make_string("gap:" + this->alias);
			break;
		}

		this->status = rc;
		ctx->result = this->result;
		return rc;
	}
}

//#define KEYWORD_TEST 0//1
#if KEYWORD_TEST
int main()
{
	Ckeyword k;
	k.set_word("if");
	return k.resolve_kind() == KeywordKind::if_ ? 0 : 1;
}
#endif
