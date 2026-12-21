#include "tree_code.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdlib.h>
#include <string.h>

namespace n_tree {

	namespace {

		static std::string tc_trim(const std::string &s)
		{
			size_t b = 0;
			size_t e = s.size();
			while (b < e && isspace((unsigned char)s[b])) ++b;
			while (e > b && isspace((unsigned char)s[e - 1])) --e;
			return s.substr(b, e - b);
		}

		static std::string tc_lower(const std::string &s)
		{
			std::string out = s;
			for (size_t i = 0; i < out.size(); ++i) out[i] = (char)tolower((unsigned char)out[i]);
			return out;
		}

		static std::string tc_basename(const std::string &path)
		{
			size_t p = path.find_last_of("/\\");
			return (p == std::string::npos) ? path : path.substr(p + 1);
		}

		static std::string tc_extension(const std::string &path)
		{
			std::string base = tc_basename(path);
			size_t dot = base.find_last_of('.');
			if (dot == std::string::npos || dot == 0 || dot + 1 >= base.size()) return std::string();
			return tc_lower(base.substr(dot + 1));
		}

		static bool tc_ident_like(const std::string &s)
		{
			if (s.empty()) return false;
			unsigned char c = (unsigned char)s[0];
			return isalpha(c) || c == '_' || c >= 0x80 || c == '$' || c == '@';
		}

		static std::string tc_join(const std::vector<std::string> &parts, const char *sep)
		{
			std::string out;
			for (size_t i = 0; i < parts.size(); ++i)
			{
				if (i) out += sep;
				out += parts[i];
			}
			return out;
		}

		//Trim raw source text to a reasonable node value length.
		static std::string tc_clip(const std::string &s, size_t max_len = 512)
		{
			if (s.size() <= max_len) return s;
			return s.substr(0, max_len) + "...";
		}

		struct HeaderInfo
		{
			bool valid;
			bool is_class_like;
			bool is_branch;
			bool takes_body;
			bool is_constructor;
			bool is_destructor;
			bool is_lambda;
			bool is_method;
			bool is_objc_method;
			bool is_class_method;
			bool has_expr_body;
			bool is_preprocessor;
			std::string category;//class/function/control/import/variable/statement/access/label/preprocessor
			std::string kind;
			std::string name;
			std::string type_name;
			std::string value;
			std::string keyword;
			std::string branch_word;
			std::string block_closer;
			std::string bases;
			int keyword_tok;
			int name_tok;
			int begin_tok;
			int end_tok;
			int paren_open;
			int paren_close;
			int op_tok;
			int target_begin;
			int target_end;
			int body_expr_begin;
			int body_expr_end;
			std::vector<int> modifiers;
			std::vector<int> annotations;
			std::vector<int> tokens;
			std::vector<std::pair<int, int> > target_ranges;
			HeaderInfo()
				: valid(false), is_class_like(false), is_branch(false), takes_body(false), is_constructor(false),
				is_destructor(false), is_lambda(false), is_method(false), is_objc_method(false),
				is_class_method(false), has_expr_body(false), is_preprocessor(false), keyword_tok(-1), name_tok(-1), begin_tok(-1),
				end_tok(-1), paren_open(-1), paren_close(-1), op_tok(-1), target_begin(-1), target_end(-1),
				body_expr_begin(-1), body_expr_end(-1) {}
		};

		struct CodeParser
		{
			Ctree &out;
			const CtreeCodeProfile &p;
			const std::vector<CtreeToken> &toks;
			const CtreeBuildOptions &opt;
			std::string language;
			tree_node *root;
			size_t node_count;
			bool limit_hit;
			std::string owner_class;//enclosing class/struct/trait/impl name for ctor/dtor heuristics
			std::vector<std::string> owner_kinds;
			int expr_depth;
			bool generic_mode;

			CodeParser(Ctree &o, const CtreeCodeProfile &profile, const std::vector<CtreeToken> &t,
				const CtreeBuildOptions &options, const std::string &lang)
				: out(o), p(profile), toks(t), opt(options), language(lang), root(nullptr), node_count(0),
				limit_hit(false), expr_depth(0), generic_mode(profile.code == "generic")
			{
			}

			//---- token helpers ----
			int size() const { return (int)this->toks.size(); }
			bool valid(int i) const { return i >= 0 && i < (int)this->toks.size(); }
			bool is_newline(int i) const { return this->valid(i) && (this->toks[i].kind == (int)CtreeTokenKind::newline); }
			bool is_comment(int i) const { return this->valid(i) && (this->toks[i].kind == (int)CtreeTokenKind::comment); }
			bool is_indent(int i) const
			{
				return this->valid(i) && (this->toks[i].kind == (int)CtreeTokenKind::indent ||
					this->toks[i].kind == (int)CtreeTokenKind::dedent);
			}
			bool is_eof(int i) const { return this->valid(i) && (this->toks[i].kind == (int)CtreeTokenKind::eof); }
			bool is_sig(int i) const
			{
				return this->valid(i) && !this->is_newline(i) && !this->is_indent(i) && !this->is_eof(i) &&
					!this->is_comment(i);
			}
			int next_sig(int i, int end, bool skip_comments = true) const
			{
				while (i < end && i < (int)this->toks.size())
				{
					if (skip_comments)
					{
						if (this->is_sig(i)) return i;
					}
					else if (this->is_newline(i) || this->is_indent(i) || this->is_eof(i))
					{
						//skip only trivia
					}
					else return i;
					++i;
				}
				return -1;
			}
			int prev_sig(int i, int begin, bool skip_comments = true) const
			{
				while (i > begin && i >= 0 && i < (int)this->toks.size())
				{
					--i;
					if (skip_comments)
					{
						if (this->is_sig(i)) return i;
					}
					else if (!this->is_newline(i) && !this->is_indent(i) && !this->is_eof(i)) return i;
				}
				return -1;
			}
			bool word_is(int i, const char *w) const
			{
				return this->valid(i) && this->toks[i].text == w;
			}
			bool is_annotation_token(int i) const
			{
				if (!this->valid(i) || (this->toks[i].kind != (int)CtreeTokenKind::identifier &&
					this->toks[i].kind != (int)CtreeTokenKind::keyword)) return false;
				const std::string &t = this->toks[i].text;
				if (t.empty()) return false;
				for (std::set<std::string>::const_iterator it = this->p.annotation_prefixes.begin();
					it != this->p.annotation_prefixes.end(); ++it)
				{
					if (!it->empty() && t.compare(0, it->size(), *it) == 0) return true;
				}
				return false;
			}
			bool is_modifier_token(int i) const
			{
				if (!this->valid(i)) return false;
				return this->p.is_modifier_word(this->toks[i].text);
			}
			bool is_statement_word(int i) const
			{
				if (!this->valid(i)) return false;
				const std::string &t = this->toks[i].text;
				return this->p.is_class_word(t) || this->p.is_function_word(t) || this->p.is_control_word(t) ||
					this->p.is_import_word(t);
			}

			//---- diagnostics ----
			void diag(const std::string &severity, const std::string &code, const std::string &message,
				int tok_index, size_t length = 0)
			{
				CtreeDiagnostic d;
				d.severity = severity;
				d.code = code;
				d.message = message;
				d.line = this->valid(tok_index) ? this->toks[tok_index].line : 0;
				d.col = this->valid(tok_index) ? this->toks[tok_index].col : 0;
				d.offset = this->valid(tok_index) ? this->toks[tok_index].offset : 0;
				d.length = length;
				this->out.diagnostics.push_back(d);
			}
			void diag_at(const std::string &severity, const std::string &code, const std::string &message,
				int line, int col, size_t offset)
			{
				CtreeDiagnostic d;
				d.severity = severity;
				d.code = code;
				d.message = message;
				d.line = line;
				d.col = col;
				d.offset = offset;
				d.length = 0;
				this->out.diagnostics.push_back(d);
			}

			//---- node helpers ----
			bool at_limit() const
			{
				return this->opt.max_nodes > 0 && this->node_count >= this->opt.max_nodes;
			}
			tree_node *new_node(tree_node *parent, const std::string &kind, const std::string &name = "",
				const std::string &value = "", const std::string &role = "")
			{
				tree_node *n;
				if (this->at_limit())
				{
					if (!this->limit_hit)
					{
						this->limit_hit = true;
						this->diag_at("warning", "node-limit", "node limit reached; tree is incomplete",
							this->valid(0) ? this->toks[0].line : 0, 1, 0);
					}
					return nullptr;
				}
				n = this->out.create_node(parent, kind, name, value);
				if (n == nullptr) return nullptr;
				++this->node_count;
				n->role = role;
				return n;
			}
			void set_span(tree_node *n, int begin, int end)
			{
				size_t off;
				size_t end_off;
				if (n == nullptr || !this->valid(begin)) return;
				if (end < begin || !this->valid(end)) end = begin;
				//Keep spans on significant tokens when possible.
				while (begin < end && !this->is_sig(begin)) ++begin;
				while (end > begin && !this->is_sig(end)) --end;
				off = this->toks[begin].offset;
				end_off = this->toks[end].offset + this->toks[end].length;
				n->line = this->toks[begin].line;
				n->col = this->toks[begin].col;
				n->end_line = this->toks[end].end_line;
				n->end_col = this->toks[end].end_col;
				n->offset = off;
				n->length = (end_off >= off) ? (end_off - off) : 0;
				n->token_begin = begin;
				n->token_end = end;
			}
			std::string raw_text(int begin, int end) const
			{
				if (!this->valid(begin) || !this->valid(end)) return std::string();
				if (end < begin) return std::string();
				size_t off = this->toks[begin].offset;
				size_t end_off = this->toks[end].offset + this->toks[end].length;
				if (end_off < off || end_off > this->out.source_text.size()) return std::string();
				return tc_clip(tc_trim(this->out.source_text.substr(off, end_off - off)));
			}
			std::vector<int> sig_indices(int begin, int end) const
			{
				std::vector<int> v;
				int i;
				for (i = begin; i <= end && i < (int)this->toks.size(); ++i)
				{
					if (this->is_sig(i)) v.push_back(i);
				}
				return v;
			}
			std::string join_tokens(const std::vector<int> &v, int begin_pos = 0, int end_pos = -1) const
			{
				std::string out;
				int e = (end_pos < 0) ? (int)v.size() - 1 : end_pos;
				for (int i = begin_pos; i <= e && i < (int)v.size(); ++i)
				{
					if (i > begin_pos) out += " ";
					out += this->toks[v[i]].text;
				}
				return out;
			}
			void add_comment(tree_node *parent, int idx)
			{
				if (!this->opt.include_comments || parent == nullptr || !this->valid(idx)) return;
				tree_node *c = this->new_node(parent, "Comment", "", this->toks[idx].text, "comment");
				if (c == nullptr) return;
				this->set_span(c, idx, idx);
				c->set_attr("line", std::to_string((long long)this->toks[idx].line));
			}
			//Emit comment nodes for comments in [begin,end] under parent; returns count.
			int emit_comments(tree_node *parent, int begin, int end)
			{
				int count = 0;
				for (int i = begin; i <= end && i < (int)this->toks.size(); ++i)
				{
					if (this->is_comment(i)) { this->add_comment(parent, i); ++count; }
				}
				return count;
			}
			//Match (), [], {} from open idx; ignores comments/newlines. Returns close idx or -1.
			int match_pair(int open_idx, int end_idx) const
			{
				std::string open = this->toks[open_idx].text;
				std::string close;
				int depth = 0;
				if (open == "(") close = ")";
				else if (open == "[") close = "]";
				else if (open == "{") close = "}";
				else return -1;
				for (int i = open_idx; i <= end_idx && i < (int)this->toks.size(); ++i)
				{
					if (this->is_comment(i) || this->is_newline(i) || this->is_indent(i) || this->is_eof(i)) continue;
					const std::string &t = this->toks[i].text;
					if (t == open) ++depth;
					else if (t == close)
					{
						--depth;
						if (depth == 0) return i;
					}
				}
				return -1;
			}
			//Split [begin,end) at top-level delimiter token text. Returns ranges (begin,end inclusive).
			std::vector<std::pair<int, int> > split_top(int begin, int end, const std::string &delim) const
			{
				std::vector<std::pair<int, int> > parts;
				int depth = 0;
				int start = -1;
				int last_sig = -1;
				for (int i = begin; i < end && i < (int)this->toks.size(); ++i)
				{
					if (this->is_comment(i) || this->is_newline(i) || this->is_indent(i) || this->is_eof(i)) continue;
					const std::string &t = this->toks[i].text;
					if (t == "(" || t == "[" || t == "{") ++depth;
					else if (t == ")" || t == "]" || t == "}") { if (depth > 0) --depth; }
					if (depth == 0 && t == delim)
					{
						if (last_sig >= 0) parts.push_back(std::make_pair((start < 0) ? last_sig : start, last_sig));
						start = -1;
						last_sig = -1;
						continue;
					}
					if (this->is_sig(i))
					{
						if (start < 0) start = i;
						last_sig = i;
					}
				}
				if (last_sig >= 0) parts.push_back(std::make_pair((start < 0) ? last_sig : start, last_sig));
				return parts;
			}
			int find_top(int begin, int end, const std::string &needle) const
			{
				int depth = 0;
				for (int i = begin; i <= end && i < (int)this->toks.size(); ++i)
				{
					if (this->is_comment(i) || this->is_newline(i) || this->is_indent(i) || this->is_eof(i)) continue;
					const std::string &t = this->toks[i].text;
					if (t == "(" || t == "[" || t == "{") ++depth;
					else if (t == ")" || t == "]" || t == "}") { if (depth > 0) --depth; }
					if (depth == 0 && t == needle) return i;
				}
				return -1;
			}
			//Locate a matching close-delimiter from a token that may be an opener; handles nested.
			int skip_parens(int open_idx, int end_idx) const
			{
				if (!this->valid(open_idx)) return -1;
				const std::string &t = this->toks[open_idx].text;
				if (t != "(" && t != "[" && t != "{" && t != "<") return -1;
				if (t == "<") return open_idx;//angle brackets are not tracked generically
				return this->match_pair(open_idx, end_idx);
			}
			bool is_class_like_parent(tree_node *n) const
			{
				if (n == nullptr) return false;
				return n->kind == "Class" || n->kind == "Struct" || n->kind == "Interface" || n->kind == "Trait" ||
					n->kind == "Protocol" || n->kind == "Enum" || n->kind == "Impl" || n->kind == "Object" ||
					n->kind == "Extension" || n->kind == "Actor" || n->kind == "Record" ||
					n->kind == "Mixin" || n->kind == "ClassDef" || n->kind == "Implementation";
			}
			std::string enclosing_class_name(tree_node *parent) const
			{
				tree_node *n = parent;
				while (n != nullptr)
				{
					if (this->is_class_like_parent(n) && !n->name.empty()) return n->name;
					n = n->parent;
				}
				return std::string();
			}

			//Expression parser entry (implemented below).
			tree_node *parse_expr(tree_node *parent, const std::string &role, int begin, int end,
				bool allow_comments = true);
			//Structural helpers (implemented below).
			HeaderInfo classify_header(int begin, int end, tree_node *parent, bool brace_style);
			tree_node *materialize_header(tree_node *parent, HeaderInfo &h, int begin, int end,
				const std::string &parent_role = "declaration");
			void add_annotations(tree_node *node, const std::vector<int> &ann_toks);
			void add_parameters(tree_node *fn, int open_idx, int close_idx);
			void parse_brace();
			int parse_brace_scope(tree_node *scope, int pos, int end, bool single, const std::string &end_word);
			void parse_end();
			void parse_shell();
			void parse_indent();
			void parse_sql();
		};

	}

}

namespace n_tree {

	namespace {

		static int tc_expr_prec(const std::string &op, bool &right_assoc, bool &is_assign)
		{
			right_assoc = false;
			is_assign = false;
			if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=" ||
				op == "**=" || op == "&=" || op == "|=" || op == "^=" || op == "<<=" || op == ">>=" ||
				op == ">>>=" || op == ":=" || op == "<-" || op == "?\?=" || op == "&&=" || op == "||=")
			{
				is_assign = true;
				right_assoc = true;
				return 1;
			}
			if (op == "=>" || op == "->") { right_assoc = true; return 2; }
			if (op == "??" || op == "or" || op == "||") { right_assoc = (op == "??"); return 3; }
			if (op == "&&" || op == "and") return 4;
			if (op == "|") return 5;
			if (op == "^") return 6;
			if (op == "&") return 7;
			if (op == "==" || op == "!=" || op == "===" || op == "!==" || op == "=~" || op == "!~") return 8;
			if (op == "<" || op == ">" || op == "<=" || op == ">=" || op == "<=>" || op == "in" ||
				op == "is" || op == "instanceof" || op == "as" || op == "|>") return 9;
			if (op == "<<" || op == ">>" || op == ">>>" || op == ".." || op == "..." || op == "..=") return 10;
			if (op == "+" || op == "-") return 11;
			if (op == "*" || op == "/" || op == "%" || op == "//") return 12;
			if (op == "**") { right_assoc = true; return 13; }
			return 0;
		}

		struct ExprParser
		{
			CodeParser &P;
			std::vector<int> idx;
			size_t pos;
			int depth;

			ExprParser(CodeParser &parser, const std::vector<int> &tokens, int d = 0)
				: P(parser), idx(tokens), pos(0), depth(d) {}

			int match_idx(size_t open_pos) const
			{
				std::vector<std::string> stack;
				for (size_t k = open_pos; k < this->idx.size(); ++k)
				{
					const std::string &t = this->P.toks[this->idx[k]].text;
					if (t == "(" || t == "[" || t == "{") stack.push_back(t);
					else if (t == ")" || t == "]" || t == "}")
					{
						if (stack.empty()) return -1;
						std::string o = stack.back();
						stack.pop_back();
						if ((o == "(" && t != ")") || (o == "[" && t != "]") || (o == "{" && t != "}")) return -1;
						if (stack.empty()) return (int)k;
					}
				}
				return -1;
			}

			std::vector<std::pair<int, int> > split_idx(size_t begin, size_t end) const
			{
				std::vector<std::pair<int, int> > out;
				std::vector<std::string> stack;
				size_t start = begin;
				size_t last = begin;
				bool have = false;
				for (size_t k = begin; k < end && k < this->idx.size(); ++k)
				{
					const std::string &t = this->P.toks[this->idx[k]].text;
					if (t == "(" || t == "[" || t == "{") stack.push_back(t);
					else if (t == ")" || t == "]" || t == "}") { if (!stack.empty()) stack.pop_back(); }
					if (stack.empty() && t == ",")
					{
						if (have) out.push_back(std::make_pair((int)start, (int)last));
						have = false;
						start = k + 1;
						continue;
					}
					if (!have) { start = k; have = true; }
					last = k;
				}
				if (have) out.push_back(std::make_pair((int)start, (int)last));
				return out;
			}

			//Build an expression from idx positions [b,e] by delegating to P.parse_expr.
			tree_node *subexpr(tree_node *parent, const std::string &role, int b, int e)
			{
				if (b < 0 || e < b || (size_t)b >= this->idx.size() || (size_t)e >= this->idx.size()) return nullptr;
				return this->P.parse_expr(parent, role, this->idx[(size_t)b], this->idx[(size_t)e]);
			}

			tree_node *parse_expression(tree_node *parent, const std::string &role, int min_prec)
			{
				tree_node *left;

				if (this->depth > 256 || this->P.expr_depth > 512)
				{
					if (this->pos < this->idx.size())
					{
						tree_node *raw = this->P.new_node(parent, "Raw", "", this->P.raw_text(this->idx[this->pos],
							this->idx[this->idx.size() - 1]), role);
						this->pos = this->idx.size();
						return raw;
					}
					return nullptr;
				}
				this->depth++;
				this->P.expr_depth++;
				left = this->parse_unary(parent, role);
				while (left != nullptr && this->pos < this->idx.size())
				{
					int ti = this->idx[this->pos];
					const std::string &op = this->P.toks[ti].text;
					if (op == "?" && min_prec <= 2)
					{
						tree_node *ternary;
						tree_node *then_node;
						tree_node *else_node;
						int begin_tok = (left->token_begin >= 0) ? left->token_begin : ti;
						++this->pos;
						ternary = this->P.new_node(parent, "Ternary", "?:", "", role);
						if (ternary == nullptr) break;
						left->detach();
						left->role = "condition";
						ternary->add_sub_node(left);
						then_node = this->parse_expression(ternary, "then", 2);
						(void)then_node;
						if (this->pos < this->idx.size() && this->P.toks[this->idx[this->pos]].text == ":")
						{
							++this->pos;
							else_node = this->parse_expression(ternary, "else", 2);
							(void)else_node;
						}
						{
							int end_tok = (this->pos > 0) ? this->idx[this->pos - 1] : ti;
							this->P.set_span(ternary, begin_tok, end_tok);
							ternary->set_attr("operator", "?:");
						}
						left = ternary;
						continue;
					}
					{
						bool right_assoc = false;
						bool is_assign = false;
						int prec = tc_expr_prec(op, right_assoc, is_assign);
						tree_node *bin;
						tree_node *right_node;
						int begin_tok;
						int end_tok;
						if (prec == 0 || prec < min_prec) break;
						begin_tok = (left->token_begin >= 0) ? left->token_begin : ti;
						++this->pos;
						bin = this->P.new_node(parent, is_assign ? "Assign" : "Binary", op, "", role);
						if (bin == nullptr) break;
						bin->set_attr("operator", op);
						left->detach();
						left->role = is_assign ? "target" : "left";
						bin->add_sub_node(left);
						right_node = this->parse_expression(bin, is_assign ? "value" : "right",
							right_assoc ? prec : prec + 1);
						end_tok = (right_node != nullptr && right_node->token_end >= 0) ? right_node->token_end : ti;
						this->P.set_span(bin, begin_tok, end_tok);
						left = bin;
					}
				}
				--this->P.expr_depth;
				--this->depth;
				return left;
			}

			tree_node *parse_unary(tree_node *parent, const std::string &role)
			{
				if (this->pos < this->idx.size())
				{
					int ti = this->idx[this->pos];
					const std::string &t = this->P.toks[ti].text;
					bool is_unary = (t == "!" || t == "~" || t == "-" || t == "+" || t == "*" || t == "&" ||
						t == "++" || t == "--" || t == "await" || t == "new" || t == "typeof" || t == "delete" ||
						t == "void" || t == "not" || t == "ref" || t == "mut" || t == "throw" || t == "...");
					if (is_unary)
					{
						std::string kind = "Unary";
						if (t == "new") kind = "New";
						else if (t == "await" || t == "yield") kind = "Await";
						++this->pos;
						tree_node *node = this->P.new_node(parent, kind, t, "", role);
						if (node == nullptr) return nullptr;
						node->set_attr("operator", t);
						this->parse_unary(node, "operand");
						this->P.set_span(node, ti, (this->pos > 0) ? this->idx[this->pos - 1] : ti);
						return node;
					}
				}
				tree_node *base = this->parse_primary(parent, role);
				return this->parse_postfix(parent, role, base);
			}

			tree_node *parse_primary(tree_node *parent, const std::string &role)
			{
				int ti;
				std::string t;
				int kind;

				if (this->pos >= this->idx.size()) return nullptr;
				ti = this->idx[this->pos];
				t = this->P.toks[ti].text;
				kind = this->P.toks[ti].kind;
				if (t == "(" || t == "[" || t == "{")
				{
					int close_pos = this->match_idx(this->pos);
					tree_node *node;
					std::vector<std::pair<int, int> > parts;
					if (close_pos < 0)
					{
						node = this->P.new_node(parent, "Unknown", t, "", role);
						this->pos++;
						return node;
					}
					if (t == "(")
					{
						node = this->P.new_node(parent, "Paren", "()", "", role);
						if (node == nullptr) return nullptr;
						if ((size_t)close_pos > this->pos + 1)
						{
							this->subexpr(node, "value", (int)this->pos + 1, close_pos - 1);
						}
						this->P.set_span(node, ti, this->idx[(size_t)close_pos]);
						this->pos = (size_t)close_pos + 1;
						return node;
					}
					if (t == "[")
					{
						node = this->P.new_node(parent, "Array", "[]", "", role);
						if (node == nullptr) return nullptr;
						parts = this->split_idx(this->pos + 1, (size_t)close_pos);
						for (size_t k = 0; k < parts.size(); ++k)
							this->subexpr(node, "element", parts[k].first, parts[k].second);
						this->P.set_span(node, ti, this->idx[(size_t)close_pos]);
						this->pos = (size_t)close_pos + 1;
						return node;
					}
					//object literal / map
					node = this->P.new_node(parent, "Map", "{}", "", role);
					if (node == nullptr) return nullptr;
					parts = this->split_idx(this->pos + 1, (size_t)close_pos);
					for (size_t k = 0; k < parts.size(); ++k)
					{
						int b = parts[k].first;
						int e = parts[k].second;
						int colon = -1;
						for (int j = b; j <= e; ++j)
						{
							if (this->P.toks[this->idx[(size_t)j]].text == ":")
							{
								colon = j;
								break;
							}
						}
						if (colon > b)
						{
							tree_node *prop = this->P.new_node(node, "Property", this->P.raw_text(this->idx[(size_t)b],
								this->idx[(size_t)colon - 1]), "", "property");
							if (prop != nullptr)
							{
								this->subexpr(prop, "key", b, colon - 1);
								if (colon < e) this->subexpr(prop, "value", colon + 1, e);
								this->P.set_span(prop, this->idx[(size_t)b], this->idx[(size_t)e]);
							}
						}
						else
						{
							this->subexpr(node, "element", b, e);
						}
					}
					this->P.set_span(node, ti, this->idx[(size_t)close_pos]);
					this->pos = (size_t)close_pos + 1;
					return node;
				}
				if (kind == (int)CtreeTokenKind::number || kind == (int)CtreeTokenKind::string ||
					this->P.p.is_literal_word(t))
				{
					tree_node *node = this->P.new_node(parent, "Literal", t, t, role);
					if (node == nullptr) return nullptr;
					node->type_name = (kind == (int)CtreeTokenKind::number) ? "number" :
						((kind == (int)CtreeTokenKind::string) ? "string" : "literal");
					this->P.set_span(node, ti, ti);
					this->pos++;
					return node;
				}
				{
					tree_node *node = this->P.new_node(parent, "Identifier", t, t, role);
					if (node == nullptr) return nullptr;
					node->type_name = "identifier";
					this->P.set_span(node, ti, ti);
					this->pos++;
					return node;
				}
			}

			tree_node *parse_postfix(tree_node *parent, const std::string &role, tree_node *base)
			{
				if (base == nullptr) return nullptr;
				while (this->pos < this->idx.size())
				{
					int ti = this->idx[this->pos];
					const std::string &op = this->P.toks[ti].text;
					if (op == "(")
					{
						int close_pos = this->match_idx(this->pos);
						std::vector<std::pair<int, int> > parts;
						tree_node *call;
						int begin_tok;
						if (close_pos < 0) break;
						begin_tok = (base->token_begin >= 0) ? base->token_begin : ti;
						call = this->P.new_node(parent, "Call", base->name.empty() ? base->value : base->name, "", role);
						if (call == nullptr) break;
						base->detach();
						base->role = "callee";
						call->add_sub_node(base);
						call->set_attr("callee", base->name.empty() ? base->value : base->name);
						parts = this->split_idx(this->pos + 1, (size_t)close_pos);
						for (size_t k = 0; k < parts.size(); ++k)
							this->subexpr(call, "arg", parts[k].first, parts[k].second);
						this->P.set_span(call, begin_tok, this->idx[(size_t)close_pos]);
						this->pos = (size_t)close_pos + 1;
						base = call;
						continue;
					}
					if (op == "[")
					{
						int close_pos = this->match_idx(this->pos);
						tree_node *idx_node;
						int begin_tok;
						if (close_pos < 0) break;
						begin_tok = (base->token_begin >= 0) ? base->token_begin : ti;
						idx_node = this->P.new_node(parent, "Index", base->name.empty() ? base->value : base->name, "", role);
						if (idx_node == nullptr) break;
						base->detach();
						base->role = "object";
						idx_node->add_sub_node(base);
						if ((size_t)close_pos > this->pos + 1)
							this->subexpr(idx_node, "index", (int)this->pos + 1, close_pos - 1);
						this->P.set_span(idx_node, begin_tok, this->idx[(size_t)close_pos]);
						this->pos = (size_t)close_pos + 1;
						base = idx_node;
						continue;
					}
					if (op == "." || op == "->" || op == "::" || op == "?.")
					{
						tree_node *member;
						int begin_tok = (base->token_begin >= 0) ? base->token_begin : ti;
						std::string mname;
						int mti;
						++this->pos;
						if (this->pos >= this->idx.size()) break;
						mti = this->idx[this->pos];
						mname = this->P.toks[mti].text;
						member = this->P.new_node(parent, "Member", mname, "", role);
						if (member == nullptr) break;
						base->detach();
						base->role = "object";
						member->add_sub_node(base);
						member->set_attr("operator", op);
						{
							tree_node *mi = this->P.new_node(member, "Identifier", mname, mname, "member");
							if (mi != nullptr) this->P.set_span(mi, mti, mti);
						}
						this->P.set_span(member, begin_tok, mti);
						++this->pos;
						base = member;
						continue;
					}
					if (op == "++" || op == "--")
					{
						tree_node *post = this->P.new_node(parent, "Postfix", op, "", role);
						if (post == nullptr) break;
						base->detach();
						base->role = "operand";
						post->add_sub_node(base);
						post->set_attr("operator", op);
						this->P.set_span(post, (base->token_begin >= 0) ? base->token_begin : ti, ti);
						++this->pos;
						base = post;
						continue;
					}
					break;
				}
				return base;
			}

			tree_node *parse_top(tree_node *parent, const std::string &role)
			{
				tree_node *root_expr = this->parse_expression(parent, role, 1);
				if (root_expr == nullptr) return nullptr;
				if (this->pos < this->idx.size())
				{
					tree_node *seq = this->P.new_node(parent, "Sequence", "", "", role);
					tree_node *raw;
					int end_tok = this->idx[this->idx.size() - 1];
					if (seq != nullptr)
					{
						root_expr->detach();
						root_expr->role = "expr";
						seq->add_sub_node(root_expr);
						raw = this->P.new_node(seq, "Raw", "", this->P.raw_text(this->idx[this->pos], end_tok), "tail");
						if (raw != nullptr) this->P.set_span(raw, this->idx[this->pos], end_tok);
						this->P.set_span(seq, (root_expr->token_begin >= 0) ? root_expr->token_begin : end_tok, end_tok);
						return seq;
					}
				}
				return root_expr;
			}
		};

		tree_node *CodeParser::parse_expr(tree_node *parent, const std::string &role, int begin, int end,
			bool allow_comments)
		{
			std::vector<int> v;
			ExprParser *ep;
			tree_node *result;
			(void)allow_comments;
			for (int i = begin; i <= end && i < (int)this->toks.size(); ++i)
			{
				if (this->is_sig(i)) v.push_back(i);
			}
			if (v.empty()) return nullptr;
			ep = new ExprParser(*this, v, 0);
			result = ep->parse_top(parent, role);
			delete ep;
			return result;
		}

	}

}

namespace n_tree {

	namespace {

		static std::string tc_class_kind(const std::string &word)
		{
			if (word == "class" || word == "case" || word == "setClass" || word == "setRefClass") return "Class";
			if (word == "struct") return "Struct";
			if (word == "interface" || word == "@interface") return "Interface";
			if (word == "trait") return "Trait";
			if (word == "protocol" || word == "@protocol") return "Protocol";
			if (word == "enum") return "Enum";
			if (word == "union") return "Union";
			if (word == "namespace" || word == "package") return "Namespace";
			if (word == "module") return "Module";
			if (word == "impl") return "Impl";
			if (word == "type") return "Type";
			if (word == "object" || word == "companion") return "Object";
			if (word == "record") return "Record";
			if (word == "extension") return "Extension";
			if (word == "actor") return "Actor";
			if (word == "mixin") return "Mixin";
			if (word == "classdef") return "ClassDef";
			if (word == "@implementation") return "Implementation";
			return "Class";
		}

		static std::string tc_control_kind(const std::string &word)
		{
			if (word == "if") return "If";
			if (word == "unless") return "Unless";
			if (word == "elif" || word == "elseif" || word == "elsif") return "Elif";
			if (word == "else") return "Else";
			if (word == "for" || word == "foreach") return "For";
			if (word == "while") return "While";
			if (word == "until") return "Until";
			if (word == "do") return "Do";
			if (word == "switch") return "Switch";
			if (word == "select") return "Select";
			if (word == "case") return "Case";
			if (word == "default") return "Default";
			if (word == "when") return "When";
			if (word == "otherwise") return "Otherwise";
			if (word == "try") return "Try";
			if (word == "catch" || word == "except") return "Catch";
			if (word == "finally") return "Finally";
			if (word == "rescue") return "Rescue";
			if (word == "ensure") return "Ensure";
			if (word == "return") return "Return";
			if (word == "throw" || word == "raise" || word == "die") return "Throw";
			if (word == "break") return "Break";
			if (word == "continue" || word == "next" || word == "redo" || word == "retry") return "Continue";
			if (word == "pass") return "Pass";
			if (word == "assert") return "Assert";
			if (word == "yield") return "Yield";
			if (word == "match") return "Match";
			if (word == "guard") return "Guard";
			if (word == "defer") return "Defer";
			if (word == "repeat") return "Repeat";
			if (word == "with") return "With";
			if (word == "synchronized") return "Synchronized";
			if (word == "lock") return "Lock";
			if (word == "begin") return "Begin";
			if (word == "spmd") return "Spmd";
			if (word == "go") return "Go";
			if (word == "await") return "Await";
			if (word == "del") return "Delete";
			if (word == "goto") return "Goto";
			if (word == "exit") return "Exit";
			if (word == "trap") return "Trap";
			if (word == "time") return "Time";
			if (word == "declare") return "Declare";
			if (word == "yield") return "Yield";
			return "Control";
		}

		static bool tc_is_branch_word(const std::string &w)
		{
			return w == "else" || w == "elif" || w == "elseif" || w == "elsif" || w == "when" ||
				w == "catch" || w == "except" || w == "finally" || w == "rescue" || w == "ensure" ||
				w == "otherwise" || w == "default" || w == "@else" || w == "@catch" || w == "@finally";
		}

		static bool tc_control_no_body(const std::string &w)
		{
			return w == "return" || w == "throw" || w == "raise" || w == "die" || w == "break" ||
				w == "continue" || w == "next" || w == "redo" || w == "retry" || w == "pass" ||
				w == "assert" || w == "yield" || w == "del" || w == "goto" || w == "exit" ||
				w == "trap" || w == "await" || w == "go" || w == "defer" || w == "case" ||
				w == "default" || w == "when" || w == "otherwise";
		}

		static bool tc_is_ident_text(const std::string &t)
		{
			return tc_ident_like(t) && t != "@" && t != "$" && t != "#";
		}

		static std::string tc_unquote(const std::string &s)
		{
			if (s.size() >= 2 && ((s[0] == '"' && s[s.size() - 1] == '"') || (s[0] == '\'' && s[s.size() - 1] == '\'')))
				return s.substr(1, s.size() - 2);
			if (s.size() >= 2 && s[0] == '`' && s[s.size() - 1] == '`') return s.substr(1, s.size() - 2);
			return s;
		}

		HeaderInfo CodeParser::classify_header(int begin, int end, tree_node *parent, bool brace_style)
		{
			HeaderInfo h;
			std::vector<int> v;
			size_t k = 0;
			int f;
			std::string ft;

			for (int i = begin; i <= end && i < (int)this->toks.size(); ++i)
			{
				if (this->is_sig(i)) v.push_back(i);
			}
			while (!v.empty() && this->toks[v.back()].text == ";") v.pop_back();
			if (v.empty()) return h;
			h.valid = true;
			h.tokens = v;
			h.begin_tok = v.front();
			h.end_tok = v.back();
			h.value = this->raw_text(v.front(), v.back());
			h.category = "statement";
			h.kind = "Statement";
			if (this->generic_mode)
			{
				//No profile: emit a concrete token/statement tree, never guessed declarations.
				const std::string &ft0 = this->toks[v.front()].text;
				if (tc_ident_like(ft0)) h.name = ft0;
				return h;
			}

			//1. leading annotations and C++ [[attributes]]
			while (k < v.size())
			{
				const std::string &t = this->toks[v[k]].text;
				if (t == "[" && k + 1 < v.size() && this->toks[v[k + 1]].text == "[")
				{
					int depth = 0;
					while (k < v.size())
					{
						const std::string &x = this->toks[v[k]].text;
						if (x == "[") ++depth;
						else if (x == "]") { --depth; if (depth <= 0) { ++k; break; } }
						++k;
					}
					continue;
				}
				if (this->p.code == "cs" && t == "[" && k + 1 < v.size() && this->toks[v[k + 1]].text != "[")
				{
					int depth = 0;
					while (k < v.size())
					{
						const std::string &x = this->toks[v[k]].text;
						if (x == "[") ++depth;
						else if (x == "]") { --depth; if (depth <= 0) { ++k; break; } }
						++k;
					}
					continue;
				}
				if (this->is_annotation_token(v[k]) && !this->p.is_class_word(t) &&
					!this->p.is_function_word(t) && !this->p.is_control_word(t) && !this->p.is_import_word(t))
				{
					h.annotations.push_back(v[k]);
					++k;
					if (k < v.size() && this->toks[v[k]].text == "(")
					{
						int c = this->match_pair(v[k], v.back());
						if (c >= 0)
						{
							for (size_t q = k; q < v.size(); ++q)
							{
								if (v[q] == c) { k = q + 1; break; }
							}
						}
					}
					continue;
				}
				break;
			}
			//2. access labels (C++ public:, C# etc.) and goto labels
			if (k + 1 < v.size() && this->toks[v[k + 1]].text == ":")
			{
				std::string t0 = this->toks[v[k]].text;
				if (t0 == "public" || t0 == "private" || t0 == "protected" || t0 == "internal" || t0 == "package")
				{
					h.category = "access";
					h.kind = "Access";
					h.name = t0;
					h.keyword = t0;
					h.keyword_tok = v[k];
					h.value = t0;
					return h;
				}
				if (k + 2 == v.size() && !this->p.is_control_word(t0) && !this->p.is_class_word(t0) &&
					!this->p.is_import_word(t0) && !this->p.is_function_word(t0))
				{
					h.category = "label";
					h.kind = "Label";
					h.name = t0;
					h.keyword = t0;
					h.keyword_tok = v[k];
					h.value = t0;
					return h;
				}
			}
			//3. modifiers / template prefix / generic annotations
			while (k < v.size())
			{
				const std::string &t = this->toks[v[k]].text;
				if (this->is_annotation_token(v[k]) && !this->p.is_class_word(t) &&
					!this->p.is_function_word(t) && !this->p.is_control_word(t) && !this->p.is_import_word(t))
				{
					h.annotations.push_back(v[k]);
					++k;
					if (k < v.size() && this->toks[v[k]].text == "(")
					{
						int c = this->match_pair(v[k], v.back());
						if (c >= 0)
						{
							for (size_t q = k; q < v.size(); ++q)
							{
								if (v[q] == c) { k = q + 1; break; }
							}
						}
					}
					continue;
				}
				if (t == "template" && k + 1 < v.size() && this->toks[v[k + 1]].text == "<")
				{
					h.modifiers.push_back(v[k]);
					{
						int depth = 0;
						++k;
						while (k < v.size())
						{
							const std::string &x = this->toks[v[k]].text;
							if (x == "<") ++depth;
							else if (x == ">") { --depth; if (depth <= 0) { ++k; break; } }
							++k;
						}
					}
					continue;
				}
				if (this->p.is_modifier_word(t) && !this->p.is_class_word(t) && !this->p.is_function_word(t) &&
					!this->p.is_control_word(t) && !this->p.is_import_word(t) && this->p.block_pairs.count(t) == 0)
				{
					h.modifiers.push_back(v[k]);
					++k;
					continue;
				}
				break;
			}
			if (k >= v.size())
			{
				h.category = "statement";
				h.kind = "Statement";
				return h;
			}
			f = v[k];
			ft = this->toks[f].text;
			{
				std::string low = tc_lower(ft);

				//ObjC @class forward declaration -> import-like
				if (ft == "@class")
				{
					h.category = "import";
					h.kind = "Import";
					h.keyword = ft;
					h.keyword_tok = f;
					h.name = tc_trim(this->raw_text(f, v.back()).substr(ft.size()));
					h.value = this->raw_text(f, v.back());
					h.takes_body = false;
					return h;
				}

				//Scala case class / case object
				bool case_class = false;
				size_t class_pos = k;
				std::string class_word = ft;
				if (low == "case" && k + 1 < v.size())
				{
					std::string nxt = this->toks[v[k + 1]].text;
					if (nxt == "class" || nxt == "object")
					{
						case_class = true;
						class_pos = k + 1;
						class_word = nxt;
					}
				}
				//4. class-like declarations
				if (case_class || this->p.is_class_word(class_word))
				{
					bool is_type_decl = (class_word == "type");
					bool is_impl = (class_word == "impl");
					bool is_r_class = (class_word == "setClass" || class_word == "setRefClass");
					bool is_perl_pkg = (class_word == "package");
					std::string kind = case_class ? "Class" : tc_class_kind(class_word);
					size_t name_pos = class_pos + 1;
					std::string name;
					std::string bases;
					int name_tok = -1;

					h.category = "class";
					h.is_class_like = true;
					h.takes_body = true;
					h.keyword = class_word;
					h.keyword_tok = v[class_pos];
					h.type_name = class_word;
					if (is_impl)
					{
						int for_tok = -1;
						for (size_t j = class_pos + 1; j < v.size(); ++j)
						{
							if (this->toks[v[j]].text == "for") { for_tok = v[j]; break; }
						}
						if (for_tok >= 0)
						{
							//trait/generic tokens before 'for' form bases; name after for
							name_pos = 0;
							for (size_t j = class_pos + 1; j < v.size(); ++j)
							{
								if (v[j] == for_tok) { name_pos = j + 1; break; }
							}
							if (name_pos > 0 && name_pos < v.size())
							{
								name = this->join_tokens(v, (int)name_pos, (int)v.size() - 1);
								name_tok = v[name_pos];
							}
							{
								std::vector<std::string> b;
								for (size_t j = class_pos + 1; j < v.size() && v[j] != for_tok; ++j)
									b.push_back(this->toks[v[j]].text);
								bases = tc_join(b, " ");
							}
						}
						else
						{
							name_pos = class_pos + 1;
							if (name_pos < v.size())
							{
								if (this->toks[v[name_pos]].text == "<")
								{
									int depth = 0;
									while (name_pos < v.size())
									{
										const std::string &x = this->toks[v[name_pos]].text;
										if (x == "<") ++depth;
										else if (x == ">") { --depth; if (depth <= 0) { ++name_pos; break; } }
										++name_pos;
									}
								}
								if (name_pos < v.size())
								{
									name = this->toks[v[name_pos]].text;
									name_tok = v[name_pos];
								}
							}
						}
					}
					else if (is_r_class)
					{
						for (size_t j = class_pos + 1; j < v.size(); ++j)
						{
							const std::string &x = this->toks[v[j]].text;
							if (x == "(" || x == "," || x == ")" || x == "c" || x == "where") continue;
							if (!x.empty() && (x[0] == '"' || x[0] == '\''))
							{
								name = tc_unquote(x);
								name_tok = v[j];
								break;
							}
							if (tc_is_ident_text(x) && name.empty())
							{
								name = x;
								name_tok = v[j];
								break;
							}
						}
					}
					else if (is_perl_pkg)
					{
						std::vector<std::string> parts;
						for (size_t j = class_pos + 1; j < v.size(); ++j)
						{
							if (this->toks[v[j]].text == ";") break;
							parts.push_back(this->toks[v[j]].text);
						}
						name = tc_join(parts, "");
						if (class_pos + 1 < v.size()) name_tok = v[class_pos + 1];
					}
					else if (class_word == "companion" && class_pos + 1 < v.size() &&
						this->toks[v[class_pos + 1]].text == "object")
					{
						name_pos = class_pos + 2;
						if (name_pos < v.size() && tc_is_ident_text(this->toks[v[name_pos]].text))
						{
							name = this->toks[v[name_pos]].text;
							name_tok = v[name_pos];
						}
						else
						{
							name = "Companion";
							name_tok = v[class_pos];
						}
					}
					else if (class_word == "enum" && name_pos < v.size() &&
						(this->toks[v[name_pos]].text == "class" || this->toks[v[name_pos]].text == "struct"))
					{
						++name_pos;
						if (name_pos < v.size())
						{
							name = this->toks[v[name_pos]].text;
							name_tok = v[name_pos];
						}
					}
					else if (is_type_decl)
					{
						if (name_pos < v.size() && tc_is_ident_text(this->toks[v[name_pos]].text))
						{
							name = this->toks[v[name_pos]].text;
							name_tok = v[name_pos];
							++name_pos;
						}
						for (size_t j = name_pos; j < v.size(); ++j)
						{
							const std::string &x = this->toks[v[j]].text;
							if (x == "struct") { kind = "Struct"; break; }
							if (x == "interface") { kind = "Interface"; break; }
						}
					}
					else
					{
						//skip generic angle parameters after name-position
						if (name_pos < v.size() && this->toks[v[name_pos]].text == "<")
						{
							int depth = 0;
							while (name_pos < v.size())
							{
								const std::string &x = this->toks[v[name_pos]].text;
								if (x == "<") ++depth;
								else if (x == ">") { --depth; if (depth <= 0) { ++name_pos; break; } }
								++name_pos;
							}
						}
						if (name_pos < v.size())
						{
							const std::string &nt = this->toks[v[name_pos]].text;
							if (!nt.empty() && (nt[0] == '"' || nt[0] == '\''))
							{
								name = tc_unquote(nt);
								name_tok = v[name_pos];
							}
							else if (tc_is_ident_text(nt) || nt == "operator")
							{
								name = nt;
								name_tok = v[name_pos];
							}
						}
						//qualified names: A::B, A.B (namespace/module/package/class)
						if (!name.empty())
						{
							while (name_pos + 2 < v.size() &&
								(this->toks[v[name_pos + 1]].text == "::" || this->toks[v[name_pos + 1]].text == ".") &&
								tc_is_ident_text(this->toks[v[name_pos + 2]].text))
							{
								name += this->toks[v[name_pos + 1]].text + this->toks[v[name_pos + 2]].text;
								name_pos += 2;
							}
						}
					}
					if (name.empty()) name = "<anonymous>";

					//bases: scan after name token at top level
					{
						size_t start = name_pos + 1;
						if (name_tok >= 0)
						{
							for (size_t j = 0; j < v.size(); ++j) { if (v[j] == name_tok) { start = j + 1; break; } }
						}
						int depth = 0;
						int sep = -1;
						for (size_t j = start; j < v.size(); ++j)
						{
							const std::string &x = this->toks[v[j]].text;
							if (x == "(" || x == "[" || x == "{") ++depth;
							else if (x == ")" || x == "]" || x == "}") { if (depth > 0) --depth; }
							if (depth == 0)
							{
								if (x == ":" || x == "extends" || x == "implements" || x == "<")
								{
									sep = (int)j;
									break;
								}
							}
						}
						if (sep >= 0)
						{
							std::string sep_t = this->toks[v[(size_t)sep]].text;
							if (sep_t == "(")
							{
								int close = this->match_pair(v[(size_t)sep], v.back());
								size_t end_scan = v.size();
								if (close >= 0)
								{
									for (size_t j = (size_t)sep; j < v.size(); ++j)
									{
										if (v[j] == close) { end_scan = j; break; }
									}
								}
								std::vector<std::string> b;
								for (size_t j = (size_t)sep + 1; j < end_scan; ++j)
								{
									if (this->toks[v[j]].text == ",") { b.push_back(","); continue; }
									b.push_back(this->toks[v[j]].text);
								}
								bases = tc_join(b, " ");
								bases.erase(std::remove(bases.begin(), bases.end(), ' '), bases.end());
								std::string fixed;
								for (size_t j = (size_t)sep + 1; j < end_scan; ++j)
								{
									if (!fixed.empty()) fixed += " ";
									fixed += this->toks[v[j]].text;
								}
								bases = tc_trim(fixed);
							}
							else
							{
								std::vector<std::string> b;
								for (size_t j = (size_t)sep + 1; j < v.size(); ++j)
								{
									const std::string &x = this->toks[v[j]].text;
									if (x == "where" || x == "final" || x == "sealed") break;
									b.push_back(x);
								}
								bases = tc_trim(tc_join(b, " "));
							}
						}
						//constructor/primary-constructor parameters for class-like nodes
						if (ft == "record" || this->p.code == "kotlin" || this->p.code == "scala")
						{
							for (size_t j = start; j < v.size(); ++j)
							{
								if (this->toks[v[j]].text == "(")
								{
									int close = this->match_pair(v[j], v.back());
									if (close >= 0)
									{
										h.paren_open = v[j];
										h.paren_close = close;
									}
									break;
								}
							}
						}
						else if (!brace_style && (class_word == "class" || class_word == "module"))
						{
							//Python bases live in parentheses after the class name; not constructor params.
							for (size_t j = start; j < v.size(); ++j)
							{
								if (this->toks[v[j]].text == "(")
								{
									int close = this->match_pair(v[j], v.back());
									if (close >= 0)
									{
										std::string bt;
										for (size_t q = j + 1; q < v.size() && v[q] < close; ++q)
										{
											if (!bt.empty()) bt += " ";
											bt += this->toks[v[q]].text;
										}
										bases = tc_trim(bt);
									}
									break;
								}
							}
						}
					}
					if (is_type_decl && bases.empty())
					{
						//type Alias = Target: record target as value/alias
						int eq = this->find_top(v.front(), v.back(), "=");
						if (eq >= 0)
						{
							std::vector<std::string> b;
							int pos = 0;
							for (size_t j = 0; j < v.size(); ++j) { if (v[j] == eq) { pos = (int)j + 1; break; } }
							for (size_t j = (size_t)pos; j < v.size(); ++j) b.push_back(this->toks[v[j]].text);
							bases = tc_trim(tc_join(b, " "));
							h.is_class_like = false;//alias is a type declaration with no body
							h.takes_body = false;
						}
					}
					h.kind = kind;
					h.name = name;
					h.name_tok = name_tok;
					h.bases = bases;
					if (h.keyword_tok >= 0) h.value = this->raw_text(h.keyword_tok, v.back());
					return h;
				}

				//5. imports
				if (this->p.is_import_word(ft) || (!ft.empty() && ft[0] == '#' &&
					(ft == "#include" || ft == "#import" || ft == "#use")))
				{
					h.category = "import";
					h.kind = "Import";
					h.keyword = ft;
					h.keyword_tok = f;
					h.type_name = ft;
					h.takes_body = false;
					{
						std::string rest = (v.size() > k + 1) ? this->raw_text(v[k + 1], v.back()) : std::string();
						if (ft == "import" || ft == "from" || ft == "use" || ft == "require" ||
							ft == "include" || ft == "source" || ft == "#include" || ft == "#import" ||
							ft == "using" || ft == "package" || ft == "library" || ft == "export" || ft == "part")
						{
							//pick last string for JS from '...', first token otherwise
							h.name = this->toks[v[k]].text;
							for (size_t j = k + 1; j < v.size(); ++j)
							{
								const std::string &x = this->toks[v[j]].text;
								if (!x.empty() && (x[0] == '"' || x[0] == '\'' || x[0] == '`'))
								{
									h.name = tc_unquote(x);
								}
							}
							if (h.name == ft && k + 1 < v.size()) h.name = tc_trim(rest);
							if (!rest.empty()) h.value = tc_trim(h.value);
						}
						else
						{
							h.name = tc_trim(rest);
						}
					}
					return h;
				}

				//5b. generic block opener not otherwise categorized (MATLAB properties/methods, etc.)
				if (this->p.block_pairs.count(ft) != 0 && !this->p.is_class_word(ft) &&
					!this->p.is_function_word(ft) && !this->p.is_import_word(ft))
				{
					std::string kw = ft;
					if (!kw.empty()) kw[0] = (char)toupper((unsigned char)kw[0]);
					h.category = "control";
					h.kind = kw;
					h.name = ft;
					h.keyword = ft;
					h.keyword_tok = f;
					h.type_name = kw;
					h.takes_body = true;
					h.block_closer = this->p.block_pairs.find(ft)->second;
					return h;
				}

				//6. control / branch
				if (this->p.is_control_word(ft) || tc_is_branch_word(ft) ||
					(low == "else" && k + 1 < v.size() && this->p.is_control_word(this->toks[v[k + 1]].text)))
				{
					std::string word = ft;
					size_t cond_start = k + 1;
					bool else_if = false;
					if (low == "else" && k + 1 < v.size() &&
						(this->toks[v[k + 1]].text == "if" || this->toks[v[k + 1]].text == "unless"))
					{
						word = this->toks[v[k + 1]].text;
						cond_start = k + 2;
						else_if = true;
					}
					h.category = "control";
					h.keyword = ft;
					h.keyword_tok = f;
					h.branch_word = tc_is_branch_word(ft) ? ft : (else_if ? "else" : std::string());
					h.is_branch = !h.branch_word.empty();
					h.kind = else_if ? "Elif" : tc_control_kind(tc_is_branch_word(ft) ? ft : low);
					h.name = ft;
					h.type_name = h.kind;
					h.takes_body = !tc_control_no_body(ft) && !tc_control_no_body(word);
					if (h.kind == "Case" || h.kind == "Default" || h.kind == "When" || h.kind == "Otherwise")
						h.takes_body = (this->p.family == "indent" || this->p.family == "end" || this->p.family == "shell");
					if (h.is_branch)
					{
						//normalize branch kinds
						if (ft == "else") h.kind = else_if ? "Elif" : "Else";
						else if (ft == "elif" || ft == "elseif" || ft == "elsif") h.kind = "Elif";
						else if (ft == "catch" || ft == "except") h.kind = "Catch";
						else if (ft == "finally") h.kind = "Finally";
						else if (ft == "rescue") h.kind = "Rescue";
						else if (ft == "ensure") h.kind = "Ensure";
						else if (ft == "when") h.kind = "When";
						else if (ft == "otherwise") h.kind = "Otherwise";
						else if (ft == "default") h.kind = "Default";
						cond_start = else_if ? k + 2 : k + 1;
					}
					//strip trailing then/do/:/; from condition range
					{
						int cb = (cond_start < v.size()) ? v[cond_start] : -1;
						int ce = v.back();
						while (ce >= 0 && (this->toks[ce].text == ":" || this->toks[ce].text == "then" ||
							this->toks[ce].text == "do" || this->toks[ce].text == ";" || this->toks[ce].text == "{"))
						{
							int prev = this->prev_sig(ce - 1, cb > 0 ? cb - 1 : 0);
							if (prev < 0) { ce = -1; break; }
							ce = prev;
						}
						if (cb >= 0 && ce >= cb)
						{
							h.body_expr_begin = cb;
							h.body_expr_end = ce;
						}
					}
					return h;
				}

				//7. R named function: name <- function(...) / name = function(...)
				{
					int op = -1;
					int depth = 0;
					for (size_t j = k; j + 1 < v.size(); ++j)
					{
						const std::string &x = this->toks[v[j]].text;
						if (x == "(" || x == "[" || x == "{") ++depth;
						else if (x == ")" || x == "]" || x == "}") { if (depth > 0) --depth; }
						if (depth == 0 && (x == "<-" || x == "=") && this->toks[v[j + 1]].text == "function")
						{
							op = (int)j;
							break;
						}
					}
					if (op > (int)k)
					{
						h.category = "function";
						h.kind = "Function";
						h.keyword = "function";
						h.keyword_tok = v[(size_t)op + 1];
						h.name = this->toks[v[(size_t)op - 1]].text;
						h.name_tok = v[(size_t)op - 1];
						h.is_lambda = true;
						h.takes_body = false;//R uses braces; caller handles
						h.begin_tok = v[k];
						h.end_tok = v.back();
						for (size_t j = (size_t)op + 2; j < v.size(); ++j)
						{
							if (this->toks[v[j]].text == "(")
							{
								int close = this->match_pair(v[j], v.back());
								if (close >= 0) { h.paren_open = v[j]; h.paren_close = close; }
								break;
							}
						}
						return h;
					}
				}

				//8. function keywords
				if (this->p.is_function_word(ft) || (ft == "def" && this->p.code == "groovy"))
				{
					bool maybe_var = (ft == "def" && this->p.code == "groovy" && this->find_top(v[k], v.back(), "(") < 0);
					if (!maybe_var)
					{
						size_t psearch = k + 1;
						std::string name;
						int name_tok = -1;
						bool is_method = false;
						bool is_ctor = false;
						bool is_dtor = false;
						bool is_lambda = false;
						if (ft == "init" || ft == "deinit")
						{
							name = ft;
							name_tok = f;
							is_ctor = (ft == "init");
							is_dtor = (ft == "deinit");
							psearch = k + 1;
						}
						else if (ft == "constructor")
						{
							name = this->enclosing_class_name(parent);
							if (name.empty()) name = "constructor";
							name_tok = f;
							is_ctor = true;
							psearch = k + 1;
						}
						else if (ft == "func" && this->p.code == "go")
						{
							//Go: func [(receiver)] name(...)
							if (k + 1 < v.size() && this->toks[v[k + 1]].text == "(")
							{
								int close = this->match_pair(v[k + 1], v.back());
								if (close >= 0)
								{
									is_method = true;
									for (size_t j = 0; j < v.size(); ++j) { if (v[j] == close) { psearch = j + 1; break; } }
								}
							}
							if (psearch < v.size())
							{
								name = this->toks[v[psearch]].text;
								name_tok = v[psearch];
								psearch++;
							}
						}
						else if (ft == "function" && this->p.code == "lua")
						{
							//function a.b:c(...)
							std::string q;
							while (psearch < v.size())
							{
								const std::string &x = this->toks[v[psearch]].text;
								if (x == "(") break;
								if (x == ":" || x == "." || tc_is_ident_text(x))
								{
									q += x;
									if (name_tok < 0 && tc_is_ident_text(x)) name_tok = v[psearch];
									++psearch;
								}
								else break;
							}
							name = q.empty() ? "<anonymous>" : q;
							is_method = (q.find(':') != std::string::npos);
						}
						else if (ft == "def" && (this->p.code == "ruby"))
						{
							//def self.foo / def foo=(x) / def ==(other) / def [](i)
							std::string q;
							while (psearch < v.size())
							{
								const std::string &x = this->toks[v[psearch]].text;
								if (x == "(" || x == ";" || (x == "=" && psearch + 1 < v.size() &&
									this->toks[v[psearch + 1]].text == "function")) break;
								if (name_tok < 0 && tc_is_ident_text(x)) name_tok = v[psearch];
								if (x == "self" || x == "." || x == "[" || x == "]" || x == "=" || x == "?" ||
									x == "!" || x == "+" || x == "-" || x == "*" || x == "/" || x == "%" ||
									x == "<" || x == ">" || x == "&" || x == "|" || x == "^" || x == "~" ||
									x == "<=>" || x == "==" || x == "===" || x == "!=" || x == "<<" || x == ">>" ||
									x == "+@" || x == "-@" || tc_is_ident_text(x))
								{
									q += x;
									++psearch;
									if (x == "=" && psearch < v.size() && this->toks[v[psearch]].text == "(") break;
								}
								else break;
							}
							name = q.empty() ? "<anonymous>" : q;
							is_method = (name.find('.') != std::string::npos);
						}
						else if (ft == "function" && (this->p.code == "js" || this->p.code == "ts"))
						{
							if (psearch < v.size() && this->toks[v[psearch]].text == "*") ++psearch;
							if (psearch < v.size() && tc_is_ident_text(this->toks[v[psearch]].text))
							{
								name = this->toks[v[psearch]].text;
								name_tok = v[psearch];
								++psearch;
							}
							else
							{
								name = "<anonymous>";
								is_lambda = true;
							}
						}
						else if (ft == "function" && this->p.code == "php")
						{
							if (psearch < v.size() && this->toks[v[psearch]].text == "&") ++psearch;
							if (psearch < v.size() && tc_is_ident_text(this->toks[v[psearch]].text))
							{
								name = this->toks[v[psearch]].text;
								name_tok = v[psearch];
								++psearch;
							}
							else
							{
								name = "<anonymous>";
								is_lambda = true;
							}
						}
						else if (ft == "function" && this->p.code == "matlab")
						{
							//function [o1,o2] = name(args)
							std::string outputs;
							int eq = -1;
							for (size_t j = k + 1; j < v.size(); ++j)
							{
								if (this->toks[v[j]].text == "=") { eq = (int)j; break; }
								if (this->toks[v[j]].text == "(") break;
							}
							if (eq >= 0)
							{
								std::vector<std::string> o;
								for (size_t j = k + 1; j < (size_t)eq; ++j) o.push_back(this->toks[v[j]].text);
								outputs = tc_trim(tc_join(o, " "));
								psearch = (size_t)eq + 1;
							}
							if (psearch < v.size()) { name = this->toks[v[psearch]].text; name_tok = v[psearch]; ++psearch; }
							if (name.empty()) name = "<anonymous>";
							h.type_name = outputs;
						}
						else if (ft == "func" && this->p.code == "swift")
						{
							if (psearch < v.size())
							{
								name = this->toks[v[psearch]].text;
								name_tok = v[psearch];
								++psearch;
							}
							if (name.empty()) name = "<anonymous>";
						}
						else if (ft == "fun" && this->p.code == "kotlin")
						{
							//fun <T> Type.name(...)
							if (psearch < v.size() && this->toks[v[psearch]].text == "<")
							{
								int depth = 0;
								while (psearch < v.size())
								{
									const std::string &x = this->toks[v[psearch]].text;
									if (x == "<") ++depth;
									else if (x == ">") { --depth; if (depth <= 0) { ++psearch; break; } }
									++psearch;
								}
							}
							std::string q;
							while (psearch < v.size())
							{
								const std::string &x = this->toks[v[psearch]].text;
								if (x == "(" || x == "<") break;
								if (x == "." || tc_is_ident_text(x))
								{
									q += x;
									if (name_tok < 0 && tc_is_ident_text(x)) name_tok = v[psearch];
									++psearch;
								}
								else break;
							}
							name = q.empty() ? "<anonymous>" : q;
							is_method = (q.find('.') != std::string::npos);
						}
						else if (ft == "def" && (this->p.code == "scala" || this->p.code == "groovy"))
						{
							if (psearch < v.size()) { name = this->toks[v[psearch]].text; name_tok = v[psearch]; ++psearch; }
							if (name.empty()) name = "<anonymous>";
						}
						else if (ft == "sub" && this->p.code == "perl")
						{
							if (psearch < v.size()) { name = this->toks[v[psearch]].text; name_tok = v[psearch]; ++psearch; }
							if (name.empty()) name = "<anonymous>";
						}
						else
						{
							//default: next identifier/keyword is name; optional leading & or * or self.
							if (psearch < v.size() && (this->toks[v[psearch]].text == "&" || this->toks[v[psearch]].text == "*"))
								++psearch;
							if (psearch < v.size() && tc_is_ident_text(this->toks[v[psearch]].text))
							{
								name = this->toks[v[psearch]].text;
								name_tok = v[psearch];
								++psearch;
							}
							if (name.empty()) name = "<anonymous>";
						}
						//find params '(' after psearch
						int open = -1;
						int close = -1;
						for (size_t j = psearch; j < v.size(); ++j)
						{
							const std::string &x = this->toks[v[j]].text;
							if (x == "(") { open = v[j]; close = this->match_pair(open, v.back()); break; }
							if (x == "=" && ft == "def") break;//endless Ruby method
						}
						if (open < 0)
						{
							//Try overall header for paren (e.g. Swift attributes between func and name)
							for (size_t j = k + 1; j < v.size(); ++j)
							{
								if (this->toks[v[j]].text == "(")
								{
									open = v[j];
									close = this->match_pair(open, v.back());
									break;
								}
							}
						}
						h.category = "function";
						h.keyword = ft;
						h.keyword_tok = f;
						h.name = name;
						h.name_tok = name_tok;
						h.paren_open = open;
						h.paren_close = close;
						h.is_lambda = is_lambda || name == "<anonymous>";
						h.is_method = is_method || this->is_class_like_parent(parent);
						h.is_constructor = is_ctor;
						h.is_destructor = is_dtor;
						if (!is_ctor && !is_dtor)
						{
							std::string owner = this->enclosing_class_name(parent);
							if (!owner.empty() && name == owner) { h.is_constructor = true; is_ctor = true; }
							if (name.size() > 1 && name[0] == '~') { h.is_destructor = true; is_dtor = true; }
						}
						if (name == "deinit" || name == "__del__" || name == "__destruct" || name == "~" + name)
						{
							h.is_destructor = true;
							h.is_constructor = false;
						}
						else if (name == "__init__" || name == "__construct" || name == "initialize" ||
							name == "constructor" || ft == "init" || ft == "constructor")
						{
							h.is_constructor = true;
							h.is_destructor = false;
						}
						if (h.is_destructor) h.kind = "Destructor";
						else if (h.is_constructor) h.kind = "Constructor";
						else h.kind = "Function";
						h.type_name = "function";
						h.takes_body = true;
						//return type after ')' : Swift/Kotlin/Scala -> type; Python -> type; PHP -> : type
						if (close >= 0)
						{
							std::vector<std::string> r;
							bool started = false;
							for (size_t j = 0; j < v.size(); ++j)
							{
								if (v[j] <= close) continue;
								const std::string &x = this->toks[v[j]].text;
								if (x == "->" || x == ":" || x == "throws" || x == "rethrows" || x == "async")
								{
									if (x == "->" || x == ":") started = true;
									continue;
								}
								if (x == "{" || x == "=" || x == "where") break;
								if (started || ft == "function" || ft == "func" || ft == "fun" || ft == "def")
								{
									if (started) r.push_back(x);
								}
							}
							if (!r.empty()) h.type_name = tc_trim(tc_join(r, " "));
							//endless / expression-bodied function: top-level '=' or '=>' after close
							for (size_t j = 0; j < v.size(); ++j)
							{
								if (v[j] <= close) continue;
								const std::string &x = this->toks[v[j]].text;
								if (x == "=" || x == "=>")
								{
									int b = -1;
									for (size_t q = j + 1; q < v.size(); ++q) { b = v[q]; break; }
									if (b >= 0)
									{
										h.has_expr_body = true;
										h.body_expr_begin = b;
										h.body_expr_end = v.back();
										h.type_name = h.type_name.empty() ? "function" : h.type_name;
									}
									break;
								}
							}
						}
						return h;
					}
				}

				//9. Objective-C method: - (type)selector:(type)arg ...
				if ((ft == "-" || ft == "+") && k + 1 < v.size() && this->toks[v[k + 1]].text == "(")
				{
					int close = this->match_pair(v[k + 1], v.back());
					if (close >= 0)
					{
						std::string ret;
						std::string selector;
						for (size_t j = k + 2; j < v.size(); ++j)
						{
							if (v[j] == close) break;
							if (!ret.empty()) ret += " ";
							ret += this->toks[v[j]].text;
						}
						{
							size_t j = 0;
							while (j < v.size() && v[j] != close) ++j;
							++j;
							while (j < v.size())
							{
								const std::string &x = this->toks[v[j]].text;
								if (x == "(")
								{
									int c2 = this->match_pair(v[j], v.back());
									if (c2 >= 0)
									{
										for (size_t q = 0; q < v.size(); ++q) { if (v[q] == c2) { j = q + 1; break; } }
										continue;
									}
								}
								if (x == ";" || x == "{" || x == "{") break;
								if (x == ":" || tc_is_ident_text(x))
								{
									selector += x;
									++j;
									continue;
								}
								++j;
							}
						}
						if (!selector.empty() && selector[selector.size() - 1] == ':')
							selector.erase(selector.size() - 1);
						h.category = "function";
						h.kind = "Function";
						h.keyword = ft;
						h.keyword_tok = f;
						h.name = selector.empty() ? "<anonymous>" : selector;
						h.name_tok = f;
						h.type_name = tc_trim(ret);
						h.is_method = true;
						h.is_objc_method = true;
						h.takes_body = true;
						h.paren_open = v[k + 1];
						h.paren_close = close;
						h.is_class_method = (ft == "+");
						//ObjC parameter parsing handled separately in add_parameters via selector colon scan
						return h;
					}
				}

				//10. arrow / lambda function: f = (a) => ..., (a) => ..., x -> ...
				if (true)
				{
					int arrow = -1;
					int depth = 0;
					for (size_t j = k; j < v.size(); ++j)
					{
						const std::string &x = this->toks[v[j]].text;
						if (x == "(" || x == "[" || x == "{") ++depth;
						else if (x == ")" || x == "]" || x == "}") { if (depth > 0) --depth; }
						if (depth == 0 && (x == "=>" || x == "->"))
						{
							//Avoid C++ trailing return type: only when profile suggests lambdas
							if (this->p.code == "js" || this->p.code == "ts" || this->p.code == "scala" ||
								this->p.code == "java" || this->p.code == "kotlin" || this->p.code == "groovy" ||
								this->p.code == "csharp")
							{
								arrow = (int)j;
								break;
							}
						}
					}
					if (arrow > (int)k)
					{
						int eq = -1;
						int d2 = 0;
						for (size_t j = k; j < (size_t)arrow; ++j)
						{
							const std::string &x = this->toks[v[j]].text;
							if (x == "(" || x == "[" || x == "{") ++d2;
							else if (x == ")" || x == "]" || x == "}") { if (d2 > 0) --d2; }
							if (d2 == 0 && x == "=") { eq = (int)j; break; }
						}
						h.category = "function";
						h.kind = "Function";
						h.is_lambda = true;
						h.takes_body = true;
						h.keyword = "=>";
						h.keyword_tok = v[(size_t)arrow];
						h.op_tok = v[(size_t)arrow];
						h.is_method = this->is_class_like_parent(parent);
						if (eq > (int)k)
						{
							h.name = this->toks[v[(size_t)eq - 1]].text;
							h.name_tok = v[(size_t)eq - 1];
						}
						else
						{
							h.name = "<anonymous>";
						}
						//params between eq/start and arrow
						{
							int ps = (eq >= 0) ? eq + 1 : (int)k;
							if (ps < arrow && this->toks[v[(size_t)ps]].text == "(")
							{
								int c = this->match_pair(v[(size_t)ps], v.back());
								if (c >= 0) { h.paren_open = v[(size_t)ps]; h.paren_close = c; }
							}
						}
						//body expression after arrow (if not followed by '{')
						{
							int after = arrow + 1;
							if (after < (int)v.size())
							{
								bool body_brace = false;
								for (size_t j = (size_t)after; j < v.size(); ++j)
								{
									if (this->toks[v[j]].text == "{") { body_brace = true; break; }
								}
								if (!body_brace || after + 1 < (int)v.size())
								{
									//Only treat tokens after arrow as body expression when no '{' is present.
									bool has_brace = false;
									for (size_t j = (size_t)after; j < v.size(); ++j)
										if (this->toks[v[j]].text == "{") { has_brace = true; break; }
									if (!has_brace)
									{
										h.has_expr_body = true;
										h.body_expr_begin = v[(size_t)after];
										h.body_expr_end = v.back();
									}
								}
							}
						}
						h.end_tok = v.back();
						h.value = this->raw_text(v.front(), v.back());
						return h;
					}
				}

				//11. pattern-based C-like / Dart / JS method function
				if (true)
				{
					int open_pos = -1;
					int depth = 0;
					for (size_t j = k; j < v.size(); ++j)
					{
						const std::string &x = this->toks[v[j]].text;
						if (x == "(" && depth == 0) { open_pos = (int)j; break; }
						if (x == "[" || x == "{") ++depth;
						else if (x == "]" || x == "}") { if (depth > 0) --depth; }
					}
					if (open_pos > (int)k)
					{
						int close = this->match_pair(v[(size_t)open_pos], v.back());
						if (close >= 0)
						{
							int name_pos = open_pos - 1;
							//skip pointer/reference decorations directly before name
							while (name_pos > (int)k && (this->toks[v[(size_t)name_pos]].text == "*" ||
								this->toks[v[(size_t)name_pos]].text == "&")) --name_pos;
							const std::string &nm = this->toks[v[(size_t)name_pos]].text;
							bool name_ok = tc_is_ident_text(nm) || nm == "operator";
							bool has_eq_before = false;
							bool has_dot_before = false;
							bool has_bad_control = false;
							for (size_t j = k; j < (size_t)open_pos; ++j)
							{
								const std::string &x = this->toks[v[j]].text;
								if (x == "=" || x == ":=" || x == "<-" || x == "+=" || x == "-=") has_eq_before = true;
								if (x == "." || x == "->" || x == "?.") has_dot_before = true;
								if (x == "return" || x == "throw" || x == "new" || x == "await" || x == "yield" ||
									x == "delete" || x == "typeof" || x == "assert" || x == "raise") has_bad_control = true;
							}
							//C++ operator(): name token before '(' is 'operator' or operator symbol
							std::string op_name;
							if (nm == "operator")
							{
								op_name = "operator";
								//operator symbol is inside the parens? e.g. operator()()/operator+(...); treat name operator
							}
							else
							{
								for (size_t j = k; j < (size_t)open_pos; ++j)
								{
									if (this->toks[v[j]].text == "operator")
									{
										op_name = "operator";
										for (size_t q = j + 1; q <= (size_t)name_pos; ++q)
										{
											op_name += this->toks[v[q]].text;
											if (this->toks[v[q]].text == nm) break;
										}
										break;
									}
								}
							}
							bool owner_scope = this->is_class_like_parent(parent);
							std::string owner = this->enclosing_class_name(parent);
							bool decl_scope = (parent == nullptr) || parent->kind == "Module" || parent->kind == "Namespace" ||
								owner_scope;
							bool prefix_has_type = (open_pos > (int)k + 1) || (open_pos == (int)k + 1 &&
								(this->p.is_type_word(this->toks[v[k]].text) || this->p.type_set.count(this->toks[v[k]].text) != 0));
							bool qualifier = false;
							std::string qual_owner;
							for (size_t j = k; j < (size_t)name_pos; ++j)
							{
								if (this->toks[v[j]].text == "::")
								{
									qualifier = true;
									if (j > k) qual_owner = this->toks[v[j - 1]].text;
									break;
								}
							}
							bool dtor_name = (open_pos >= 2 && this->toks[v[(size_t)name_pos - 1]].text == "~");
							bool ctor_name = !dtor_name && ((!owner.empty() && nm == owner) ||
								nm == "constructor" || nm == "__init__" || nm == "initialize" || nm == "init" ||
								nm == "__construct" || (!qual_owner.empty() && nm == qual_owner));
							bool tail_ok = true;
							for (size_t j = (size_t)close + 1; j < v.size(); ++j)
							{
								const std::string &x = this->toks[v[j]].text;
								if (x == "=" || x == "==" || x == "{") { tail_ok = (x == "{"); if (x == "{") tail_ok = true; else { tail_ok = false; break; } }
								if (x == "const" || x == "override" || x == "final" || x == "throws" || x == "throw" ||
									x == "noexcept" || x == "->" || x == ":" || x == "async" || x == "where" ||
									x == "abstract" || x == "sealed" || x == "extern" || x == "inline" || x == "virtual")
									continue;
							}
							(void)tail_ok;
							bool valid_function = name_ok && !has_eq_before && !has_dot_before && !has_bad_control;
							if (valid_function && !decl_scope) valid_function = false;
							if (valid_function)
							{
								if (owner_scope)
								{
									//inside class: declarations/methods are accepted
									if (op_name.empty() && !(ctor_name || dtor_name || prefix_has_type || nm == "operator"))
									{
										//method shorthand foo(...) inside class accepted; calls like x.foo() rejected by dot check
									}
								}
								else
								{
									//file scope: require a return type or constructor/destructor qualifier
									if (!prefix_has_type && !dtor_name && !qualifier && op_name.empty() &&
										!(this->p.code == "js" || this->p.code == "ts" || this->p.code == "dart"))
										valid_function = false;
								}
							}
							if (valid_function)
							{
								int arrow_close = close;
								h.category = "function";
								h.keyword = "function";
								h.keyword_tok = v[(size_t)name_pos];
								h.name_tok = v[(size_t)name_pos];
								h.name = op_name.empty() ? nm : op_name;
								if (dtor_name) h.name = "~" + nm;
								if (h.name == "~" || h.name.empty()) h.name = "<anonymous>";
								h.paren_open = v[(size_t)open_pos];
								h.paren_close = arrow_close;
								h.is_method = owner_scope || !qual_owner.empty();
								h.is_destructor = (dtor_name || (h.name.size() > 1 && h.name[0] == '~'));
								h.is_constructor = (!h.is_destructor && ctor_name && (owner_scope || !qual_owner.empty() || nm == "constructor"));
								if (h.is_destructor) h.kind = "Destructor";
								else if (h.is_constructor) h.kind = "Constructor";
								else h.kind = "Function";
								h.takes_body = true;
								//return type = tokens before name, excluding qualifiers/modifiers
								if (!h.is_constructor && !h.is_destructor)
								{
									std::vector<std::string> rt;
									for (size_t j = k; j < (size_t)name_pos; ++j)
									{
										const std::string &x = this->toks[v[j]].text;
										if (dtor_name && x == "~") continue;
										if (x == "::" || x == owner) continue;
										if (this->p.is_modifier_word(x)) continue;
										if (x == "*" || x == "&") { if (!rt.empty()) rt.back() += x; continue; }
										rt.push_back(x);
									}
									h.type_name = rt.empty() ? std::string() : tc_trim(tc_join(rt, " "));
								}
								//return type after ) for Dart/arrow annotations
								if (!h.is_constructor && !h.is_destructor)
								{
									std::string after;
									for (size_t j = 0; j < v.size(); ++j) { if (v[j] == arrow_close) { for (size_t q = j + 1; q < v.size(); ++q) { const std::string &x = this->toks[v[q]].text; if (x == "->" || x == ":") continue; if (x == "{" || x == "=") break; if (!after.empty()) after += " "; after += x; } break; } }
									if (!after.empty() && h.type_name.empty()) h.type_name = after;
								}
								return h;
							}
						}
					}
				}

				//12. variable / declaration / assignment
				if (true)
				{
					int op_pos = -1;
					int depth = 0;
					for (size_t j = k; j < v.size(); ++j)
					{
						const std::string &x = this->toks[v[j]].text;
						if (x == "(" || x == "[" || x == "{") ++depth;
						else if (x == ")" || x == "]" || x == "}") { if (depth > 0) --depth; }
						if (depth == 0 && (x == "=" || x == ":=" || x == "<-" || x == "+=" || x == "-=" ||
							x == "*=" || x == "/=" || x == "%=" || x == "&=" || x == "|=" || x == "^="))
						{
							op_pos = (int)j;
							break;
						}
					}
					bool is_assign = (op_pos > (int)k);
					//special: Ruby attr_accessor :name, :age
					if (ft == "attr_accessor" || ft == "attr_reader" || ft == "attr_writer")
					{
						h.category = "variable";
						h.kind = "Variable";
						h.keyword = ft;
						h.keyword_tok = f;
						h.name = ft;
						h.type_name = "symbol";
						h.takes_body = false;
						h.target_ranges.clear();
						for (size_t j = k + 1; j < v.size(); ++j)
						{
							if (this->toks[v[j]].text == ":" || this->toks[v[j]].text == ",") continue;
							h.target_ranges.push_back(std::make_pair(v[j], v[j]));
						}
						return h;
					}
					if (is_assign)
					{
						std::vector<std::pair<int, int> > targets = this->split_top(v[k], v[(size_t)op_pos], ",");
						if (targets.empty()) targets.push_back(std::make_pair(v[k], v[(size_t)op_pos - 1]));
						h.category = "variable";
						h.kind = "Variable";
						h.keyword = "assign";
						h.keyword_tok = v[k];
						h.op_tok = v[(size_t)op_pos];
						h.target_ranges.clear();
						for (size_t j = 0; j < targets.size(); ++j)
						{
							if (targets[j].first <= targets[j].second) h.target_ranges.push_back(targets[j]);
						}
						//Member/index/deref targets are statements (Assign expression), not simple variables.
						{
							bool simple_targets = !h.target_ranges.empty();
							for (size_t j = 0; j < h.target_ranges.size() && simple_targets; ++j)
							{
								std::vector<int> tv = this->sig_indices(h.target_ranges[j].first, h.target_ranges[j].second);
								if (tv.empty()) { simple_targets = false; break; }
								for (size_t q = 0; q < tv.size(); ++q)
								{
									const std::string &x = this->toks[tv[q]].text;
									if (x == "." || x == "->" || x == "[" || x == "]" || x == "++" || x == "--")
									{
										simple_targets = false;
										break;
									}
									if ((x == "*" || x == "&") && q == 0) { simple_targets = false; break; }
								}
							}
							if (!simple_targets)
							{
								h.category = "statement";
								h.kind = "Statement";
								h.name = this->toks[v[k]].text;
								h.takes_body = false;
								return h;
							}
						}
						h.target_begin = h.target_ranges.empty() ? -1 : h.target_ranges[0].first;
						h.target_end = h.target_ranges.empty() ? -1 : h.target_ranges[0].second;
						h.body_expr_begin = (op_pos + 1 < (int)v.size()) ? v[(size_t)op_pos + 1] : -1;
						h.body_expr_end = (op_pos + 1 < (int)v.size()) ? v.back() : -1;
						if (h.target_ranges.size() == 1)
						{
							int tb = h.target_ranges[0].first;
							int te = h.target_ranges[0].second;
							std::vector<int> tv = this->sig_indices(tb, te);
							//type annotation: name: Type
							int colon = -1;
							for (size_t j = 0; j < tv.size(); ++j)
							{
								if (this->toks[tv[j]].text == ":")
								{
									colon = (int)j;
									break;
								}
							}
							if (colon > 0)
							{
								h.name_tok = tv[(size_t)colon - 1];
								h.name = this->toks[h.name_tok].text;
								std::vector<std::string> ty;
								for (size_t j = (size_t)colon + 1; j < tv.size(); ++j) ty.push_back(this->toks[tv[j]].text);
								h.type_name = tc_trim(tc_join(ty, " "));
							}
							else if (this->p.name_first && tv.size() >= 2)
							{
								h.name_tok = tv[0];
								h.name = this->toks[tv[0]].text;
								std::vector<std::string> ty;
								for (size_t j = 1; j < tv.size(); ++j) ty.push_back(this->toks[tv[j]].text);
								h.type_name = tc_trim(tc_join(ty, " "));
							}
							else
							{
								//name = last identifier-like token; type = preceding tokens
								int nt = -1;
								for (size_t j = tv.size(); j > 0; --j)
								{
									if (tc_ident_like(this->toks[tv[j - 1]].text)) { nt = tv[j - 1]; break; }
								}
								if (nt < 0) nt = tv.back();
								h.name_tok = nt;
								h.name = this->toks[nt].text;
								std::vector<std::string> ty;
								for (size_t j = 0; j < tv.size(); ++j)
								{
									if (tv[j] == nt) break;
									if (this->p.is_modifier_word(this->toks[tv[j]].text)) continue;
									ty.push_back(this->toks[tv[j]].text);
								}
								h.type_name = tc_trim(tc_join(ty, " "));
							}
						}
						else
						{
							h.name = this->toks[h.target_ranges[0].first].text;
							h.name_tok = h.target_ranges[0].first;
						}
						h.takes_body = false;
						return h;
					}
					//declaration without initializer
					{
						bool has_decl_modifier = false;
						for (size_t j = 0; j < h.modifiers.size(); ++j)
						{
							const std::string &m = this->toks[h.modifiers[j]].text;
							if (m == "let" || m == "var" || m == "val" || m == "const" || m == "final" ||
								m == "static" || m == "local" || m == "my" || m == "our" || m == "state" ||
								m == "global" || m == "persistent" || m == "lateinit" || m == "readonly" ||
								m == "mutable" || m == "auto" || m == "register" || m == "extern" ||
								m == "export" || m == "declare" || m == "typeset") has_decl_modifier = true;
						}
						std::vector<int> rest;
						for (size_t j = k; j < v.size(); ++j) rest.push_back(v[j]);
						int colon_pos = -1;
						{
							int depth = 0;
							for (size_t j = 0; j < rest.size(); ++j)
							{
								const std::string &x = this->toks[rest[j]].text;
								if (x == "(" || x == "[" || x == "{" || x == "<") ++depth;
								else if (x == ")" || x == "]" || x == "}" || x == ">") { if (depth > 0) --depth; }
								if (depth == 0 && x == ":" && j > 0) { colon_pos = (int)j; break; }
							}
						}
						bool looks_like_decl = false;
						std::string name;
						std::string type;
						int name_tok = -1;
						if (parent != nullptr && (parent->kind == "Properties" || parent->kind == "Events" ||
							parent->kind == "Enumeration") && !rest.empty() &&
							tc_ident_like(this->toks[rest[0]].text))
						{
							name_tok = rest[0];
							name = this->toks[name_tok].text;
							std::vector<std::string> ty;
							for (size_t j = 1; j < rest.size(); ++j) ty.push_back(this->toks[rest[j]].text);
							type = tc_trim(tc_join(ty, " "));
							h.category = "variable";
							h.kind = "Variable";
							h.name = name;
							h.name_tok = name_tok;
							h.type_name = type;
							h.keyword = "property";
							h.takes_body = false;
							return h;
						}
						if (colon_pos > 0)
						{
							//name: Type field/declaration
							name_tok = rest[(size_t)colon_pos - 1];
							name = this->toks[name_tok].text;
							std::vector<std::string> ty;
							for (size_t j = (size_t)colon_pos + 1; j < rest.size(); ++j) ty.push_back(this->toks[rest[j]].text);
							type = tc_trim(tc_join(ty, " "));
							looks_like_decl = tc_ident_like(name);
						}
						else if (this->p.name_first && rest.size() >= 2 && tc_ident_like(this->toks[rest[0]].text) &&
							(this->p.is_type_word(this->toks[rest[1]].text) || tc_ident_like(this->toks[rest[1]].text)))
						{
							name_tok = rest[0];
							name = this->toks[name_tok].text;
							std::vector<std::string> ty;
							for (size_t j = 1; j < rest.size(); ++j) ty.push_back(this->toks[rest[j]].text);
							type = tc_trim(tc_join(ty, " "));
							looks_like_decl = true;
						}
						else if (rest.size() >= 4 && this->toks[rest.back()].text == ")" && this->is_class_like_parent(parent) == false)
						{
							//`Type name(args)` direct-initialized variable inside a function body.
							int open_pos = -1;
							int pd = 0;
							for (size_t j = 0; j < rest.size(); ++j)
							{
								const std::string &x = this->toks[rest[j]].text;
								if (x == "(" && pd == 0) { open_pos = (int)j; break; }
								if (x == "[" || x == "{") ++pd;
								else if (x == "]" || x == "}") { if (pd > 0) --pd; }
							}
							if (open_pos > 0)
							{
								int nt = rest[(size_t)open_pos - 1];
								bool name_ok = tc_ident_like(this->toks[nt].text);
								bool first_typeish = !rest.empty() && (this->p.is_type_word(this->toks[rest[0]].text) ||
									(!this->toks[rest[0]].text.empty() && isupper((unsigned char)this->toks[rest[0]].text[0])));
								bool has_type_marker = false;
								for (size_t j = 0; j + 1 < (size_t)open_pos; ++j)
								{
									const std::string &x = this->toks[rest[j]].text;
									if (x == "::" || x == "<" || x == ">" || x == "*") has_type_marker = true;
								}
								if (name_ok && (first_typeish || has_type_marker) && open_pos > 0)
								{
									std::vector<std::string> ty;
									for (size_t j = 0; j < (size_t)open_pos - 1; ++j)
									{
										const std::string &x = this->toks[rest[j]].text;
										if (this->p.is_modifier_word(x)) continue;
										ty.push_back(x);
									}
									type = tc_trim(tc_join(ty, " "));
									name = this->toks[nt].text;
									name_tok = nt;
									looks_like_decl = true;
									h.body_expr_begin = -1;
									h.body_expr_end = -1;
									h.category = "variable";
									h.kind = "Variable";
									h.name = name;
									h.name_tok = name_tok;
									h.type_name = type;
									h.keyword = "init";
									h.takes_body = false;
									return h;
								}
							}
						}
						else if (rest.size() >= 2 && (this->p.is_type_word(this->toks[rest[0]].text) ||
							this->p.is_modifier_word(this->toks[rest[0]].text) || has_decl_modifier ||
							this->is_class_like_parent(parent) ||
							(!this->toks[rest[0]].text.empty() && isupper((unsigned char)this->toks[rest[0]].text[0])) ||
							this->find_top(rest.front(), rest.back(), "::") >= 0 ||
							this->find_top(rest.front(), rest.back(), "<") >= 0))
						{
							int nt = -1;
							for (size_t j = rest.size(); j > 0; --j)
							{
								const std::string &x = this->toks[rest[j - 1]].text;
								if (tc_ident_like(x) && !this->p.is_type_word(x) && x != "const" && x != "static" &&
									x != "final" && x != "readonly" && x != "public" && x != "private" &&
									x != "protected" && x != "unsigned" && x != "signed")
								{
									nt = rest[j - 1];
									break;
								}
							}
							if (nt >= 0 && nt != rest[0])
							{
								name_tok = nt;
								name = this->toks[nt].text;
								std::vector<std::string> ty;
								for (size_t j = 0; j < rest.size(); ++j)
								{
									if (rest[j] == nt) break;
									if (this->p.is_modifier_word(this->toks[rest[j]].text)) continue;
									ty.push_back(this->toks[rest[j]].text);
								}
								type = tc_trim(tc_join(ty, " "));
								looks_like_decl = true;
							}
						}
						else if (has_decl_modifier && rest.size() == 1 && tc_ident_like(this->toks[rest[0]].text))
						{
							name_tok = rest[0];
							name = this->toks[name_tok].text;
							looks_like_decl = true;
						}
						if (looks_like_decl && !name.empty() && name != "return" && name != "import" && name != "class")
						{
							h.category = "variable";
							h.kind = "Variable";
							h.name = name;
							h.name_tok = name_tok;
							h.type_name = type;
							h.keyword = has_decl_modifier ? this->toks[h.modifiers.back()].text : std::string();
							h.takes_body = false;
							return h;
						}
					}
				}
				//13. preprocessor directives (C/C++/ObjC)
				if (!ft.empty() && ft[0] == '#')
				{
					h.category = "preprocessor";
					h.kind = "Preprocessor";
					h.is_preprocessor = true;
					h.keyword = ft;
					h.keyword_tok = f;
					h.name = ft;
					h.value = this->raw_text(v.front(), v.back());
					h.takes_body = false;
					return h;
				}
				//access labels can also appear after annotation handling
				//14. default: statement
				h.category = "statement";
				h.kind = "Statement";
				h.takes_body = false;
				{
					std::string first = this->toks[v[k]].text;
					if (tc_ident_like(first)) h.name = first;
				}
				return h;
			}
		}

	}

}

namespace n_tree {

	namespace {

		void CodeParser::add_annotations(tree_node *node, const std::vector<int> &ann_toks)
		{
			for (size_t i = 0; i < ann_toks.size(); ++i)
			{
				int ti = ann_toks[i];
				if (!this->valid(ti)) continue;
				tree_node *a = this->new_node(node, "Annotation", this->toks[ti].text, this->toks[ti].text, "annotation");
				if (a == nullptr) continue;
				this->set_span(a, ti, ti);
			}
		}

		void CodeParser::add_parameters(tree_node *fn, int open_idx, int close_idx)
		{
			std::vector<std::pair<int, int> > parts;
			if (fn == nullptr || open_idx < 0 || close_idx <= open_idx) return;
			parts = this->split_top(open_idx + 1, close_idx, ",");
			for (size_t part_i = 0; part_i < parts.size(); ++part_i)
			{
				std::vector<int> tv = this->sig_indices(parts[part_i].first, parts[part_i].second);
				size_t start = 0;
				size_t end = tv.size();
				std::vector<std::string> mods;
				std::string variadic;
				std::string by_ref;
				std::string label;
				std::string pname;
				std::string ptype;
				std::string default_text;
				int name_tok = -1;
				int default_begin = -1;
				int default_end = -1;
				int eq_pos = -1;
				int colon_pos = -1;
				bool keyword_param = false;

				if (tv.empty()) continue;
				//leading annotations and parameter modifiers
				while (start < end)
				{
					int ti = tv[start];
					const std::string &x = this->toks[ti].text;
					if (this->is_annotation_token(ti) && !this->p.is_type_word(x))
					{
						++start;
						continue;
					}
					if (x == "vararg" || x == "final" || x == "const" || x == "public" || x == "private" ||
						x == "protected" || x == "internal" || x == "readonly" || x == "ref" || x == "out" ||
						x == "in" || x == "params" || x == "this" || x == "mut" || x == "static")
					{
						mods.push_back(x);
						++start;
						continue;
					}
					break;
				}
				if (start >= end) continue;
				//top-level default '=' (but not '=>'/'==')
				{
					int depth = 0;
					for (size_t j = start; j < end; ++j)
					{
						const std::string &x = this->toks[tv[j]].text;
						if (x == "(" || x == "[" || x == "{" || x == "<") ++depth;
						else if (x == ")" || x == "]" || x == "}" || x == ">") { if (depth > 0) --depth; }
						if (depth == 0 && x == "=" && (j == 0 || this->toks[tv[j - 1]].text != "="))
						{
							eq_pos = (int)j;
							break;
						}
					}
				}
				if (eq_pos >= 0)
				{
					default_begin = tv[(size_t)eq_pos + 1];
					default_end = tv.back();
					default_text = this->raw_text(default_begin, default_end);
					end = (size_t)eq_pos;
				}
				if (start >= end) continue;
				//top-level ':' type annotation (not '::')
				{
					int depth = 0;
					for (size_t j = start; j < end; ++j)
					{
						const std::string &x = this->toks[tv[j]].text;
						if (x == "(" || x == "[" || x == "{" || x == "<") ++depth;
						else if (x == ")" || x == "]" || x == "}" || x == ">") { if (depth > 0) --depth; }
						if (depth == 0 && x == ":")
						{
							colon_pos = (int)j;
							break;
						}
					}
				}
				if (colon_pos >= 0)
				{
					//name is the last identifier before colon; optional Swift external label first
					std::vector<int> names;
					for (size_t j = start; j < (size_t)colon_pos; ++j)
					{
						const std::string &x = this->toks[tv[j]].text;
						if (x == "..." || x == ".." || x == "*" || x == "**" || x == "&")
						{
							if (x == "..." || x == "..") variadic = x;
							else by_ref = x;
							continue;
						}
						if (tc_ident_like(x)) names.push_back(tv[j]);
					}
					if (!names.empty())
					{
						name_tok = names.back();
						pname = this->toks[name_tok].text;
						if (names.size() >= 2 && (this->p.code == "swift" || this->p.code == "objc"))
							label = this->toks[names[names.size() - 2]].text;
					}
					std::vector<std::string> ty;
					for (size_t j = (size_t)colon_pos + 1; j < end; ++j)
					{
						const std::string &x = this->toks[tv[j]].text;
						if (x == "..." || x == "..") { variadic = x; continue; }
						ty.push_back(x);
					}
					ptype = tc_trim(tc_join(ty, " "));
					if (this->toks[tv[end - 1]].text == ":") keyword_param = true;
				}
				else
				{
					//strip colons at end (Ruby keyword arg name:)
					if (end > start && this->toks[tv[end - 1]].text == ":")
					{
						keyword_param = true;
						--end;
					}
					//variadic prefix markers
					while (start < end)
					{
						const std::string &x = this->toks[tv[start]].text;
						if (x == "..." || x == "..") { variadic = x; ++start; }
						else if (x == "*" || x == "**" || x == "&") { by_ref = x; ++start; }
						else break;
					}
					if (start >= end) continue;
					std::vector<int> ids;
					for (size_t j = start; j < end; ++j)
					{
						const std::string &x = this->toks[tv[j]].text;
						if (tc_ident_like(x)) ids.push_back(tv[j]);
					}
					if (ids.empty()) ids.push_back(tv[start]);
					if (this->p.name_first)
					{
						name_tok = ids.front();
						pname = this->toks[name_tok].text;
						std::vector<std::string> ty;
						for (size_t j = start; j < end; ++j)
						{
							if (tv[j] == name_tok) continue;
							ty.push_back(this->toks[tv[j]].text);
						}
						ptype = tc_trim(tc_join(ty, " "));
					}
					else if (this->p.code == "js" || this->p.code == "ts" || this->p.code == "ruby" ||
						this->p.code == "lua" || this->p.code == "perl" || this->p.code == "r" ||
						this->p.code == "matlab" || this->p.code == "shell")
					{
						name_tok = ids.front();
						pname = this->toks[name_tok].text;
						//PHP/Ruby type before name is rare; keep any remaining tokens as type
						std::vector<std::string> ty;
						for (size_t j = start; j < end; ++j)
						{
							if (tv[j] == name_tok) continue;
							ty.push_back(this->toks[tv[j]].text);
						}
						ptype = tc_trim(tc_join(ty, " "));
					}
					else
					{
						name_tok = ids.back();
						pname = this->toks[name_tok].text;
						std::vector<std::string> ty;
						for (size_t j = start; j < end; ++j)
						{
							if (tv[j] == name_tok) break;
							if (this->p.is_modifier_word(this->toks[tv[j]].text)) continue;
							ty.push_back(this->toks[tv[j]].text);
						}
						ptype = tc_trim(tc_join(ty, " "));
					}
				}
				if (pname.empty()) pname = "<param>";
				{
					tree_node *param = this->new_node(fn, "Parameter", pname, default_text, "param");
					if (param == nullptr) continue;
					param->type_name = ptype;
					this->set_span(param, tv[start], tv[end - 1]);
					if (name_tok >= 0) param->set_attr("name_tok", std::to_string((long long)name_tok));
					if (!mods.empty()) param->set_attr("modifiers", tc_join(mods, " "));
					if (!variadic.empty()) param->set_attr("variadic", "1");
					if (!by_ref.empty()) param->set_attr("by_ref", by_ref);
					if (!label.empty()) param->set_attr("label", label);
					if (keyword_param) param->set_attr("keyword", "1");
					if (!default_text.empty() && this->opt.include_expressions && default_begin >= 0)
					{
						this->parse_expr(param, "default", default_begin, default_end);
					}
				}
			}
		}

		tree_node *CodeParser::materialize_header(tree_node *parent, HeaderInfo &h, int begin, int end,
			const std::string &parent_role)
		{
			tree_node *node = nullptr;
			std::string role = parent_role;
			std::string mods;
			std::vector<int> mod_vec = h.modifiers;
			size_t mi;

			if (!h.valid) return nullptr;
			for (mi = 0; mi < mod_vec.size(); ++mi) mods += this->toks[mod_vec[mi]].text + " ";
			mods = tc_trim(mods);

			if (h.category == "access") return nullptr;
			if (h.category == "label")
			{
				node = this->new_node(parent, "Label", h.name, h.name, "label");
				if (node != nullptr) this->set_span(node, begin, end);
				return node;
			}
			if (h.category == "variable" && h.keyword.size() >= 5 && h.keyword.compare(0, 5, "attr_") == 0 &&
				!h.target_ranges.empty())
			{
				tree_node *first = nullptr;
				for (size_t t = 0; t < h.target_ranges.size(); ++t)
				{
					int tb = h.target_ranges[t].first;
					std::string nm = this->toks[tb].text;
					tree_node *vn = this->new_node(parent, "Variable", nm, this->raw_text(begin, end), "variable");
					if (vn == nullptr) continue;
					vn->type_name = "symbol";
					this->set_span(vn, tb, tb);
					if (this->is_class_like_parent(parent)) vn->set_attr("field", "1");
					vn->set_attr("accessor", h.keyword);
					if (first == nullptr) first = vn;
				}
				if (first != nullptr) this->add_annotations(first, h.annotations);
				return first;
			}

			if (h.category == "variable" && h.target_ranges.size() >= 2)
			{
				tree_node *first = nullptr;
				tree_node *value_expr = nullptr;
				int init_begin = h.body_expr_begin;
				int init_end = h.body_expr_end;
				for (size_t t = 0; t < h.target_ranges.size(); ++t)
				{
					int tb = h.target_ranges[t].first;
					int te = h.target_ranges[t].second;
					std::vector<int> tv = this->sig_indices(tb, te);
					std::string name;
					std::string type;
					int name_tok = -1;
					int colon = -1;
					for (size_t j = 0; j < tv.size(); ++j)
					{
						if (this->toks[tv[j]].text == ":") { colon = (int)j; break; }
					}
					if (colon > 0)
					{
						name_tok = tv[(size_t)colon - 1];
						name = this->toks[name_tok].text;
						std::vector<std::string> ty;
						for (size_t j = (size_t)colon + 1; j < tv.size(); ++j) ty.push_back(this->toks[tv[j]].text);
						type = tc_trim(tc_join(ty, " "));
					}
					else
					{
						for (size_t j = tv.size(); j > 0; --j)
						{
							if (tc_ident_like(this->toks[tv[j - 1]].text)) { name_tok = tv[j - 1]; break; }
						}
						if (name_tok < 0 && !tv.empty()) name_tok = tv.back();
						name = (name_tok >= 0) ? this->toks[name_tok].text : std::string("<var>");
						std::vector<std::string> ty;
						for (size_t j = 0; j < tv.size(); ++j)
						{
							if (tv[j] == name_tok) break;
							if (this->p.is_modifier_word(this->toks[tv[j]].text)) continue;
							ty.push_back(this->toks[tv[j]].text);
						}
						type = tc_trim(tc_join(ty, " "));
					}
					{
						tree_node *vn = this->new_node(parent, "Variable", name, this->raw_text(tb, te), "variable");
						int attr_i;
						if (vn == nullptr) continue;
						vn->type_name = type;
						this->set_span(vn, tb, te);
						if (t == 0) this->set_span(vn, begin, end);
						if (!mods.empty()) vn->set_attr("modifiers", mods);
						if (this->is_class_like_parent(parent)) vn->set_attr("field", "1");
						attr_i = -1;
						for (size_t q = 0; q < mod_vec.size(); ++q)
						{
							const std::string &m = this->toks[mod_vec[q]].text;
							if (m == "const" || m == "final" || m == "readonly" || m == "val") attr_i = 1;
						}
						if (attr_i == 1) vn->set_attr("constant", "1");
						if (value_expr == nullptr && this->opt.include_expressions && init_begin >= 0)
							value_expr = this->parse_expr(vn, "value", init_begin, init_end);
						if (first == nullptr) first = vn;
					}
				}
				if (first != nullptr) this->add_annotations(first, h.annotations);
				return first;
			}

			if (h.category == "variable")
			{
				node = this->new_node(parent, "Variable", h.name, h.value, "variable");
				if (node == nullptr) return nullptr;
				node->type_name = h.type_name;
				this->set_span(node, begin, end);
				if (!mods.empty()) node->set_attr("modifiers", mods);
				if (!h.keyword.empty() && h.keyword != "assign") node->set_attr("keyword", h.keyword);
				if (this->is_class_like_parent(parent)) node->set_attr("field", "1");
				for (mi = 0; mi < mod_vec.size(); ++mi)
				{
					const std::string &m = this->toks[mod_vec[mi]].text;
					if (m == "const" || m == "final" || m == "readonly" || m == "val") node->set_attr("constant", "1");
				}
				if (h.keyword.size() >= 6 && h.keyword.compare(0, 6, "attr_") == 0)
				{
					node->type_name = "symbol";
					node->set_attr("accessor", h.keyword);
					node->value = h.name;
				}
				this->add_annotations(node, h.annotations);
				if (h.op_tok >= 0 && this->opt.include_expressions && h.body_expr_begin >= 0)
					this->parse_expr(node, "value", h.body_expr_begin, h.body_expr_end);
				return node;
			}

			if (h.category == "import")
			{
				node = this->new_node(parent, "Import", h.name, h.value, "import");
				if (node == nullptr) return nullptr;
				node->type_name = h.type_name;
				this->set_span(node, begin, end);
				if (!mods.empty()) node->set_attr("modifiers", mods);
				this->add_annotations(node, h.annotations);
				return node;
			}

			if (h.category == "preprocessor")
			{
				node = this->new_node(parent, "Preprocessor", h.name, h.value, "directive");
				if (node == nullptr) return nullptr;
				node->type_name = h.keyword;
				this->set_span(node, begin, end);
				return node;
			}

			if (h.category == "class")
			{
				node = this->new_node(parent, h.kind, h.name, h.value, "declaration");
				if (node == nullptr) return nullptr;
				node->type_name = h.type_name;
				this->set_span(node, begin, end);
				if (!mods.empty()) node->set_attr("modifiers", mods);
				if (!h.bases.empty()) node->set_attr("bases", h.bases);
				if (!h.keyword.empty()) node->set_attr("keyword", h.keyword);
				this->add_annotations(node, h.annotations);
				if (h.paren_open >= 0 && h.paren_close > h.paren_open)
					this->add_parameters(node, h.paren_open, h.paren_close);
				return node;
			}

			if (h.category == "function")
			{
				tree_node *fn;
				role = (h.is_method || h.is_constructor || h.is_destructor) ? "method" : "declaration";
				node = this->new_node(parent, h.kind, h.name, h.value, role);
				if (node == nullptr) return nullptr;
				fn = node;
				fn->type_name = h.type_name;
				this->set_span(fn, begin, end);
				if (!mods.empty()) fn->set_attr("modifiers", mods);
				if (!h.keyword.empty()) fn->set_attr("keyword", h.keyword);
				if (h.is_method) fn->set_attr("method", "1");
				if (h.is_lambda) fn->set_attr("lambda", "1");
				if (h.is_constructor) fn->set_attr("constructor", "1");
				if (h.is_destructor) fn->set_attr("destructor", "1");
				if (h.is_objc_method)
				{
					fn->set_attr("objc_method", "1");
					if (h.is_class_method) fn->set_attr("class_method", "1");
				}
				if (h.is_objc_method)
				{
					//Params come from selector colons: -(type)sel:(type)name ...; find colons after return paren
					std::vector<int> tv = this->sig_indices(begin, end);
					for (size_t j = 0; j < tv.size(); ++j)
					{
						if (tv[j] <= h.paren_close) continue;
						if (this->toks[tv[j]].text != ":") continue;
						//look for (type) paramname after colon, or bare identifier
						size_t q = j + 1;
						std::string ptype;
						std::string pname;
						int pbegin = tv[j];
						int pend = tv[j];
						if (q < tv.size() && this->toks[tv[q]].text == "(")
						{
							int close = this->match_pair(tv[q], end);
							if (close >= 0)
							{
								std::vector<std::string> ty;
								for (size_t r = q + 1; r < tv.size() && tv[r] < close; ++r) ty.push_back(this->toks[tv[r]].text);
								ptype = tc_trim(tc_join(ty, " "));
								for (size_t r = 0; r < tv.size(); ++r) { if (tv[r] == close) { q = r + 1; break; } }
							}
						}
						if (q < tv.size() && tc_ident_like(this->toks[tv[q]].text))
						{
							pname = this->toks[tv[q]].text;
							pend = tv[q];
							++q;
						}
						tree_node *param = this->new_node(fn, "Parameter", pname.empty() ? "<param>" : pname, "", "param");
						if (param != nullptr)
						{
							param->type_name = ptype;
							this->set_span(param, pbegin, pend);
						}
					}
				}
				else if (h.paren_open >= 0 && h.paren_close > h.paren_open)
				{
					this->add_parameters(fn, h.paren_open, h.paren_close);
				}
				this->add_annotations(fn, h.annotations);
				if (h.has_expr_body && this->opt.include_expressions && h.body_expr_begin >= 0)
					this->parse_expr(fn, "body", h.body_expr_begin, h.body_expr_end);
				return fn;
			}

			if (h.category == "control")
			{
				role = h.is_branch ? "branch" : "control";
				node = this->new_node(parent, h.kind, h.name, h.value, role);
				if (node == nullptr) return nullptr;
				node->type_name = h.kind;
				this->set_span(node, begin, end);
				if (!mods.empty()) node->set_attr("modifiers", mods);
				if (!h.keyword.empty()) node->set_attr("keyword", h.keyword);
				if (h.is_branch) node->set_attr("branch", h.branch_word.empty() ? h.keyword : h.branch_word);
				this->add_annotations(node, h.annotations);
				if (this->opt.include_expressions && h.body_expr_begin >= 0 && h.body_expr_end >= h.body_expr_begin)
				{
					std::string erole = "condition";
					if (h.kind == "Return" || h.kind == "Throw" || h.kind == "Yield" || h.kind == "Assert" ||
						h.kind == "Delete" || h.kind == "Exit" || h.kind == "Await")
						erole = "value";
					else if (h.kind == "Case" || h.kind == "Default" || h.kind == "When" || h.kind == "Otherwise")
						erole = "pattern";
					else if (h.is_branch && (h.kind == "Else" || h.kind == "Finally" || h.kind == "Ensure"))
						erole = "value";
					this->parse_expr(node, erole, h.body_expr_begin, h.body_expr_end);
				}
				return node;
			}

			//statement
			node = this->new_node(parent, "Statement", h.name, h.value, "statement");
			if (node == nullptr) return nullptr;
			this->set_span(node, begin, end);
			if (!mods.empty()) node->set_attr("modifiers", mods);
			this->add_annotations(node, h.annotations);
			if (this->opt.include_expressions)
			{
				std::vector<int> tv = h.tokens;
				if (!tv.empty()) this->parse_expr(node, "expression", tv.front(), tv.back());
			}
			return node;
		}

	}

}

namespace n_tree {

	namespace {

		static bool tc_binary_continuation(const std::string &t)
		{
			return t == "=" || t == "+" || t == "-" || t == "*" || t == "/" || t == "%" || t == "&&" ||
				t == "||" || t == "&" || t == "|" || t == "^" || t == "==" || t == "!=" || t == "<" ||
				t == ">" || t == "<=" || t == ">=" || t == "=>" || t == "->" || t == "<-" || t == ":=" ||
				t == "," || t == "." || t == "?." || t == "::" || t == "?" || t == ":" || t == "+=" ||
				t == "-=" || t == "*=" || t == "/=" || t == "??" || t == "|>" || t == "**";
		}

		void CodeParser::parse_brace()
		{
			std::string closer = (this->p.family == "objc") ? "@end" : "}";
			(void)this->parse_brace_scope(this->root, 0, this->size() - 1, false, closer);
		}

		int CodeParser::parse_brace_scope(tree_node *scope, int pos, int end, bool single,
			const std::string &close_word)
		{
			tree_node *stmt_parent = scope;
			std::string pending_access;
			int i = pos;

			while (i <= end && i < this->size() && !this->limit_hit)
			{
				if (this->is_newline(i) || this->is_indent(i) || this->is_eof(i)) { ++i; continue; }
				if (this->is_comment(i)) { this->add_comment(stmt_parent, i); ++i; continue; }
				if (close_word == "}" && this->toks[i].text == "}") break;
				if (close_word == "@end" && this->toks[i].text == "@end") break;
				if (close_word != "}" && close_word != "@end" && this->toks[i].text == close_word) break;
				if (this->toks[i].text == ";") { ++i; continue; }
				if (this->p.code == "php" && (this->toks[i].text == "<?php" || this->toks[i].text == "<?=" ||
					this->toks[i].text == "?>"))
				{
					++i;
					continue;
				}
				if (this->toks[i].text == "{")
				{
					tree_node *block = this->new_node(stmt_parent, "Block", "", "", "block");
					int open = i;
					int next = this->parse_brace_scope(block, i + 1, end, false, "}");
					if (next <= end && next < this->size() && this->toks[next].text == "}")
					{
						if (block != nullptr) this->set_span(block, open, next);
						i = next + 1;
					}
					else i = next;
					if (single) break;
					continue;
				}

				{
					std::vector<int> hdr;
					int term_tok = -1;
					bool hit_brace = false;
					bool preproc = (!this->toks[i].text.empty() && this->toks[i].text[0] == '#');
					bool objc_block_header = false;
					int paren = 0;
					int bracket = 0;
					int last_sig = -1;
					bool first_token_seen = false;

					while (i <= end && i < this->size() && !this->is_eof(i))
					{
						const std::string &x = this->toks[i].text;
						if (this->is_comment(i))
						{
							this->add_comment(stmt_parent, i);
							++i;
							continue;
						}
						if (this->is_newline(i))
						{
							bool cont = false;
							int nxt = this->next_sig(i + 1, end);
							if (preproc || objc_block_header) cont = false;
							else if (this->p.semicolon_statements) cont = true;
							else if (hdr.empty()) cont = true;
							else
							{
								std::string last = this->toks[last_sig].text;
								bool all_ann = false;
								if (!hdr.empty())
								{
									const std::string &fh = this->toks[hdr.front()].text;
									if (this->is_annotation_token(hdr.front()) && !this->p.is_class_word(fh) &&
										!this->p.is_function_word(fh) && !this->p.is_control_word(fh) &&
										!this->p.is_import_word(fh))
									{
										all_ann = true;
										for (size_t q = 1; q < hdr.size(); ++q)
										{
											const std::string &x = this->toks[hdr[q]].text;
											if (this->p.is_class_word(x) || this->p.is_function_word(x) ||
												this->p.is_control_word(x) || this->p.is_import_word(x))
											{
												all_ann = false;
												break;
											}
										}
									}
									else if (this->p.code == "cs" && fh == "[")
									{
										all_ann = true;
										for (size_t q = 1; q < hdr.size(); ++q)
										{
											const std::string &x = this->toks[hdr[q]].text;
											if (this->p.is_class_word(x) || this->p.is_function_word(x) ||
												this->p.is_control_word(x) || this->p.is_import_word(x))
											{
												all_ann = false;
												break;
											}
										}
									}
								}
								if (all_ann) cont = (nxt >= 0);
								else if (tc_binary_continuation(last)) cont = (nxt >= 0);
								else if (nxt >= 0)
								{
									const std::string &nx = this->toks[nxt].text;
									if (nx == "{" || nx == "=>" || nx == "->" || nx == "." || nx == "?." || nx == "::" ||
										nx == "where" || nx == "throws" || nx == "async" || nx == "rethrows")
										cont = true;
									else if (nx == "else" || nx == "catch" || nx == "finally" || nx == "while")
										cont = false;
								}
							}
							if (cont) { ++i; continue; }
							break;
						}
						if (this->is_indent(i)) { ++i; continue; }
						if (this->p.code == "php" && x == "?>") { ++i; break; }
						if (x == ";" && paren == 0 && bracket == 0)
						{
							term_tok = i;
							++i;
							break;
						}
						if (x == "{" && paren == 0 && bracket == 0)
						{
							term_tok = i;
							hit_brace = true;
							break;
						}
						if (paren == 0 && bracket == 0 && x == close_word) break;
						if (paren == 0 && bracket == 0 && x == "}") break;
						if (paren == 0 && bracket == 0 && x == ":")
						{
							bool access = (hdr.size() == 1 && (this->toks[hdr[0]].text == "public" ||
								this->toks[hdr[0]].text == "private" || this->toks[hdr[0]].text == "protected" ||
								this->toks[hdr[0]].text == "internal"));
							bool case_colon = (!hdr.empty() && (this->toks[hdr[0]].text == "case" ||
								this->toks[hdr[0]].text == "default"));
							bool label_colon = (hdr.size() == 1 && tc_ident_like(this->toks[hdr[0]].text) &&
								!this->p.is_class_word(this->toks[hdr[0]].text) &&
								!this->p.is_control_word(this->toks[hdr[0]].text) &&
								!this->p.is_function_word(this->toks[hdr[0]].text) &&
								!this->p.is_import_word(this->toks[hdr[0]].text));
							if (label_colon && this->is_class_like_parent(scope) &&
								(this->p.code == "rs" || this->p.code == "ts" || this->p.code == "kotlin" ||
									this->p.code == "swift" || this->p.code == "scala" || this->p.code == "dart" ||
									this->p.code == "groovy" || this->p.code == "go" || this->p.code == "cs" ||
									this->p.code == "java"))
								label_colon = false;
							if (access || case_colon || label_colon)
							{
								hdr.push_back(i);
								last_sig = i;
								++i;
								break;
							}
						}
						if (x == "(") ++paren;
						else if (x == ")" && paren > 0) --paren;
						else if (x == "[") ++bracket;
						else if (x == "]" && bracket > 0) --bracket;
						if (paren == 0 && bracket == 0 && !first_token_seen)
						{
							first_token_seen = true;
							if (this->p.family == "objc" && (x == "@interface" || x == "@implementation" || x == "@protocol"))
								objc_block_header = true;
						}
						hdr.push_back(i);
						last_sig = i;
						++i;
					}
					if (hdr.empty()) continue;

					HeaderInfo h = this->classify_header(hdr.front(), hdr.back(), scope, true);
					if (!h.valid) { if (single) break; continue; }
					if (h.category == "access")
					{
						pending_access = h.name;
						if (single) break;
						continue;
					}
					if (h.category == "label")
					{
						this->materialize_header(stmt_parent, h, hdr.front(), hdr.back());
						if (single) break;
						continue;
					}
					if ((h.kind == "Case" || h.kind == "Default") &&
						(scope->kind == "Switch" || scope->kind == "Match" || scope->kind == "Select"))
					{
						tree_node *c = this->materialize_header(scope, h, hdr.front(), hdr.back(), "branch");
						if (c != nullptr)
						{
							stmt_parent = c;
							if (hit_brace && term_tok >= 0)
							{
								int next = this->parse_brace_scope(c, term_tok + 1, end, false, "}");
								if (next <= end && next < this->size() && this->toks[next].text == "}")
								{
									this->set_span(c, hdr.front(), next);
									i = next + 1;
								}
								else i = next;
							}
						}
						if (single) break;
						continue;
					}
					if (h.kind == "While" && h.keyword == "while")
					{
						tree_node *lastc = (stmt_parent->sub_node_count() > 0) ?
							stmt_parent->child(stmt_parent->sub_node_count() - 1) : nullptr;
						if (lastc != nullptr && lastc->kind == "Do")
						{
							if (this->opt.include_expressions && h.body_expr_begin >= 0 &&
								h.body_expr_end >= h.body_expr_begin)
								this->parse_expr(lastc, "condition", h.body_expr_begin, h.body_expr_end);
							if (term_tok >= 0 && !hit_brace && this->toks[term_tok].text == ";") i = term_tok + 1;
							if (single) break;
							continue;
						}
					}
					if (h.is_branch || h.kind == "Else" || h.kind == "Elif" || h.kind == "Catch" ||
						h.kind == "Finally" || h.kind == "Rescue" || h.kind == "Ensure")
					{
						tree_node *lastc = (scope->sub_node_count() > 0) ?
							scope->child(scope->sub_node_count() - 1) : nullptr;
						tree_node *branch_owner = nullptr;
						if (lastc != nullptr)
						{
							bool if_branch = (h.kind == "Else" || h.kind == "Elif");
							bool try_branch = (h.kind == "Catch" || h.kind == "Finally" || h.kind == "Rescue" ||
								h.kind == "Ensure");
							if (if_branch)
							{
								if (lastc->kind == "If" || lastc->kind == "Unless" || lastc->kind == "Elif" ||
									lastc->kind == "Else")
								{
									branch_owner = lastc;
									while (branch_owner->sub_node_count() > 0)
									{
										tree_node *sub = branch_owner->child(branch_owner->sub_node_count() - 1);
										if (sub != nullptr && (sub->kind == "Elif" || sub->kind == "Else"))
											branch_owner = sub;
										else break;
									}
								}
							}
							else if (try_branch)
							{
								if (lastc->kind == "Try" || lastc->kind == "Begin")
								{
									branch_owner = lastc;
									while (branch_owner->sub_node_count() > 0)
									{
										tree_node *sub = branch_owner->child(branch_owner->sub_node_count() - 1);
										if (sub != nullptr && (sub->kind == "Catch" || sub->kind == "Rescue" ||
											sub->kind == "Finally" || sub->kind == "Ensure"))
											branch_owner = sub;
										else break;
									}
								}
							}
						}
						if (branch_owner == nullptr) branch_owner = scope;
						h.is_branch = true;
						tree_node *bn = this->materialize_header(branch_owner, h, hdr.front(), hdr.back(), "branch");
						if (bn != nullptr && hit_brace && term_tok >= 0)
						{
							int next = this->parse_brace_scope(bn, term_tok + 1, end, false, "}");
							if (next <= end && next < this->size() && this->toks[next].text == "}")
							{
								this->set_span(bn, hdr.front(), next);
								i = next + 1;
							}
							else i = next;
						}
						else if (bn != nullptr && h.takes_body)
						{
							if (i < this->size() && this->toks[i].text == ";") ++i;
							else i = this->parse_brace_scope(bn, i, end, true, close_word);
						}
						if (single) break;
						continue;
					}

					tree_node *node = this->materialize_header(stmt_parent, h, hdr.front(), hdr.back());
					if (node != nullptr && !pending_access.empty())
					{
						node->set_attr("access", pending_access);
						pending_access.clear();
					}
					if (node == nullptr) { if (single) break; continue; }

					if (h.category == "class" && h.is_class_like)
					{
						bool objc_class_end = (this->p.family == "objc" && close_word == "@end" &&
							(h.keyword == "@interface" || h.keyword == "@implementation" || h.keyword == "@protocol"));
						if (hit_brace && term_tok >= 0)
						{
							int next = this->parse_brace_scope(node, term_tok + 1, end, false, "}");
							if (next <= end && next < this->size() && this->toks[next].text == "}")
							{
								this->set_span(node, hdr.front(), next);
								i = next + 1;
							}
							else i = next;
						}
						else if (objc_class_end)
						{
							int next = this->parse_brace_scope(node, i, end, false, "@end");
							if (next <= end && next < this->size() && this->toks[next].text == "@end")
							{
								this->set_span(node, hdr.front(), next);
								i = next + 1;
							}
							else i = next;
						}
						if (single) break;
						continue;
					}
					if (h.category == "function")
					{
						if (hit_brace && term_tok >= 0)
						{
							int next = this->parse_brace_scope(node, term_tok + 1, end, false, "}");
							if (next <= end && next < this->size() && this->toks[next].text == "}")
							{
								this->set_span(node, hdr.front(), next);
								i = next + 1;
							}
							else i = next;
						}
						if (single) break;
						continue;
					}
					if (h.category == "control")
					{
						bool no_body = (h.kind == "Return" || h.kind == "Throw" || h.kind == "Break" ||
							h.kind == "Continue" || h.kind == "Pass" || h.kind == "Assert" || h.kind == "Yield" ||
							h.kind == "Delete" || h.kind == "Await" || h.kind == "Go" || h.kind == "Defer" ||
							h.kind == "Exit" || h.kind == "Goto");
						if (hit_brace && term_tok >= 0)
						{
							int next = this->parse_brace_scope(node, term_tok + 1, end, false, "}");
							if (next <= end && next < this->size() && this->toks[next].text == "}")
							{
								this->set_span(node, hdr.front(), next);
								i = next + 1;
							}
							else i = next;
						}
						else if (!no_body)
						{
							if (i < this->size() && this->toks[i].text == ";") ++i;
							else i = this->parse_brace_scope(node, i, end, true, close_word);
						}
						if (single) break;
						continue;
					}
					if (single) break;
				}
			}
			return i;
		}

	}

}

namespace n_tree {

	namespace {

		struct IndentLine
		{
			int level;
			std::vector<int> tokens;
			int begin_tok;
			int end_tok;
			IndentLine() : level(0), begin_tok(-1), end_tok(-1) {}
		};

		void CodeParser::parse_indent()
		{
			std::vector<IndentLine> lines;
			IndentLine cur;
			int level = 0;
			bool have = false;
			int i;

			for (i = 0; i < this->size(); ++i)
			{
				if (this->is_indent(i))
				{
					if (this->toks[i].kind == (int)CtreeTokenKind::indent) ++level;
					else if (level > 0) --level;
					continue;
				}
				if (this->is_newline(i))
				{
					if (have)
					{
						cur.level = level;
						cur.end_tok = this->prev_sig(i - 1, 0, false);
						lines.push_back(cur);
						cur = IndentLine();
						have = false;
					}
					continue;
				}
				if (this->is_eof(i)) break;
				if (!have)
				{
					cur = IndentLine();
					cur.level = level;
					cur.begin_tok = i;
					have = true;
				}
				cur.tokens.push_back(i);
			}
			if (have)
			{
				cur.end_tok = this->prev_sig(this->size() - 1, 0, false);
				lines.push_back(cur);
			}

			struct ScopeEntry { int level; tree_node *node; };
			std::vector<ScopeEntry> stack;
			stack.push_back(ScopeEntry{0, this->root});
			tree_node *pending_block = nullptr;
			int pending_level = 0;
			std::vector<IndentLine> pending_decorators;

			for (size_t li = 0; li < lines.size(); ++li)
			{
				IndentLine &ln = lines[li];
				tree_node *parent;
				std::vector<int> sig;
				int first_sig = -1;
				int last_sig = -1;
				bool has_top_colon = false;
				int top_colon_pos = -1;
				bool trailing_colon = false;
				int depth = 0;

				for (size_t t = 0; t < ln.tokens.size(); ++t)
				{
					int ti = ln.tokens[t];
					if (this->is_sig(ti)) { sig.push_back(ti); }
				}
				if (sig.empty())
				{
					//comment-only lines: attach to the open pending block when inside one
					tree_node *cp;
					if (pending_block != nullptr && ln.level >= pending_level) cp = pending_block;
					else if (pending_block != nullptr) cp = pending_block;
					else cp = stack.back().node;
					for (size_t t = 0; t < ln.tokens.size(); ++t)
					{
						if (this->is_comment(ln.tokens[t])) this->add_comment(cp, ln.tokens[t]);
					}
					continue;
				}
				for (size_t t = 0; t < sig.size(); ++t)
				{
					const std::string &x = this->toks[sig[t]].text;
					if (x == "(" || x == "[" || x == "{") ++depth;
					else if (x == ")" || x == "]" || x == "}") { if (depth > 0) --depth; }
					if (depth == 0 && x == ":") { has_top_colon = true; top_colon_pos = (int)t; }
				}
				if (!sig.empty() && this->toks[sig.back()].text == ":" && top_colon_pos == (int)sig.size() - 1)
					trailing_colon = true;

				if (pending_block != nullptr)
				{
					if (ln.level > pending_level)
					{
						stack.push_back(ScopeEntry{ln.level, pending_block});
					}
					pending_block = nullptr;
				}
				while (stack.size() > 1 && ln.level < stack.back().level) stack.pop_back();
				if (ln.level > stack.back().level)
				{
					//malformed indentation: attach to the current block
					this->diag("warning", "bad-indent", "unexpected indentation", ln.begin_tok, 0);
				}
				parent = stack.back().node;
				first_sig = sig.front();
				last_sig = sig.back();

				//Emit comments in this line so none are lost.
				for (size_t t = 0; t < ln.tokens.size(); ++t)
				{
					if (this->is_comment(ln.tokens[t])) this->add_comment(parent, ln.tokens[t]);
				}

				//Decorators before class/def
				if (this->is_annotation_token(first_sig) &&
					!(sig.size() == 1 && !this->p.is_keyword(this->toks[first_sig].text) && false))
				{
					bool decorator_only = true;
					for (size_t t = 0; t < sig.size(); ++t)
					{
						const std::string &x = this->toks[sig[t]].text;
						if (this->toks[sig[t]].kind != (int)CtreeTokenKind::string &&
							this->toks[sig[t]].kind != (int)CtreeTokenKind::number &&
							x != "(" && x != ")" && x != "," && x != "." && x != "[" && x != "]" &&
							!this->is_annotation_token(sig[t]) &&
							!tc_ident_like(x) && !isdigit((unsigned char)x[0]) && x != "*" && x != "=")
						{
							decorator_only = false;
							break;
						}
					}
					//Distinguish decorator from ordinary expression starting with @ (rare in Python).
					if (!this->p.is_class_word(this->toks[first_sig].text) &&
						!this->p.is_control_word(this->toks[first_sig].text) &&
						!this->p.is_import_word(this->toks[first_sig].text))
					{
						//Only treat as decorator if line begins with @ and has no assignment/operator.
						bool has_assign = false;
						for (size_t t = 0; t < sig.size(); ++t)
							if (this->toks[sig[t]].text == "=") has_assign = true;
						if (!has_assign && decorator_only)
						{
							pending_decorators.push_back(ln);
							continue;
						}
					}
				}

				//Standalone string literal is a docstring when directly inside class/function/module.
				if (sig.size() == 1 && this->toks[first_sig].kind == (int)CtreeTokenKind::string &&
					(this->is_class_like_parent(parent) || parent == this->root || parent->kind == "Function"))
				{
					tree_node *doc = this->new_node(parent, "Docstring", "", this->toks[first_sig].text, "docstring");
					if (doc != nullptr) this->set_span(doc, first_sig, first_sig);
					continue;
				}

				//Strip trailing colon from classification range when it is a block header.
				int hdr_end_tok = last_sig;
				if (has_top_colon && trailing_colon)
				{
					hdr_end_tok = (top_colon_pos > 0) ? sig[(size_t)top_colon_pos - 1] : last_sig;
				}
				else if (has_top_colon && top_colon_pos > 0)
				{
					hdr_end_tok = last_sig;//inline suite: classify full line; body handled below
				}

				HeaderInfo h = this->classify_header(sig.front(), last_sig, parent, false);
				if (!h.valid) continue;

				//Branches attach to the previous if/try in the current parent.
				if (h.is_branch || h.kind == "Else" || h.kind == "Elif" || h.kind == "Catch" ||
					h.kind == "Finally" || h.kind == "Except" || h.kind == "Rescue" || h.kind == "Ensure")
				{
					tree_node *lastc = (parent->sub_node_count() > 0) ?
						parent->child(parent->sub_node_count() - 1) : nullptr;
					tree_node *owner = nullptr;
					bool if_branch = (h.kind == "Else" || h.kind == "Elif");
					bool try_branch = (h.kind == "Catch" || h.kind == "Finally");
					if (lastc != nullptr)
					{
						if (if_branch && (lastc->kind == "If" || lastc->kind == "Unless" || lastc->kind == "Elif" ||
							lastc->kind == "Else"))
						{
							owner = lastc;
							while (owner->sub_node_count() > 0)
							{
								tree_node *sub = owner->child(owner->sub_node_count() - 1);
								if (sub != nullptr && (sub->kind == "Elif" || sub->kind == "Else")) owner = sub;
								else break;
							}
						}
						else if (try_branch && (lastc->kind == "Try" || lastc->kind == "Begin"))
						{
							owner = lastc;
							while (owner->sub_node_count() > 0)
							{
								tree_node *sub = owner->child(owner->sub_node_count() - 1);
								if (sub != nullptr && (sub->kind == "Catch" || sub->kind == "Finally")) owner = sub;
								else break;
							}
						}
					}
					if (owner != nullptr)
					{
						h.is_branch = true;
						tree_node *bn = this->materialize_header(owner, h, first_sig, hdr_end_tok, "branch");
						if (bn != nullptr)
						{
							if (!pending_decorators.empty())
							{
								for (size_t d = 0; d < pending_decorators.size(); ++d)
								{
									IndentLine &dl = pending_decorators[d];
									tree_node *an = this->new_node(bn, "Annotation", "", this->raw_text(dl.begin_tok, dl.end_tok), "annotation");
									if (an != nullptr) this->set_span(an, dl.begin_tok, dl.end_tok);
								}
								pending_decorators.clear();
							}
							if (trailing_colon) { pending_block = bn; pending_level = ln.level; }
							continue;
						}
					}
				}

				//Normal line.
				{
					tree_node *node = this->materialize_header(parent, h, first_sig, hdr_end_tok);
					if (node == nullptr) continue;
					if (!pending_decorators.empty())
					{
						for (size_t d = 0; d < pending_decorators.size(); ++d)
						{
							IndentLine &dl = pending_decorators[d];
							tree_node *an = this->new_node(node, "Annotation", "", this->raw_text(dl.begin_tok, dl.end_tok), "annotation");
							if (an != nullptr) this->set_span(an, dl.begin_tok, dl.end_tok);
						}
						pending_decorators.clear();
					}
					bool block_kind = (h.category == "class" || h.category == "function" ||
						(h.category == "control" && h.takes_body && h.kind != "Return" && h.kind != "Throw" &&
							h.kind != "Break" && h.kind != "Continue" && h.kind != "Pass" && h.kind != "Assert" &&
							h.kind != "Yield" && h.kind != "Delete" && h.kind != "Go" && h.kind != "Defer" &&
							h.kind != "Await"));
					if (block_kind && trailing_colon)
					{
						pending_block = node;
						pending_level = ln.level;
					}
					else if (block_kind && has_top_colon && !trailing_colon && top_colon_pos > 0)
					{
						//Single-line suite: `if x: a(); b()` / `def f(): return 1`
						int body_start_tok = (top_colon_pos + 1 < (int)sig.size()) ? sig[(size_t)top_colon_pos + 1] : -1;
						if (body_start_tok >= 0)
						{
							std::vector<std::pair<int, int> > parts = this->split_top(body_start_tok, last_sig, ";");
							for (size_t q = 0; q < parts.size(); ++q)
							{
								HeaderInfo sh = this->classify_header(parts[q].first, parts[q].second, node, false);
								if (sh.valid) this->materialize_header(node, sh, parts[q].first, parts[q].second, "body");
							}
						}
					}
				}
			}
			(void)pending_decorators;
		}

	}

}

namespace n_tree {

	namespace {

		struct EndItem
		{
			int begin_tok;
			int end_tok;
			bool is_closer;
			std::string word;
			EndItem() : begin_tok(-1), end_tok(-1), is_closer(false) {}
		};

		struct EndBlockEntry
		{
			tree_node *node;
			std::string closer;
			bool branch;
		};

		static bool tc_end_is_branch(const CtreeCodeProfile &p, const std::string &w)
		{
			if (tc_is_branch_word(w)) return true;
			if (p.code == "matlab" && (w == "case" || w == "otherwise")) return true;
			if (p.code == "ruby" && w == "when") return true;
			if (p.code == "lua" && (w == "elseif" || w == "else")) return true;
			return false;
		}

		void CodeParser::parse_end()
		{
			std::vector<EndItem> items;
			std::vector<int> cur;
			std::set<std::string> closer_words;
			std::string cur_closer;
			bool cur_is_closer = false;
			int paren_depth = 0;
			int bracket_depth = 0;
			int brace_depth = 0;
			int i;

			for (std::map<std::string, std::string>::const_iterator it = this->p.block_pairs.begin();
				it != this->p.block_pairs.end(); ++it)
			{
				closer_words.insert(it->second);
			}
			for (i = 0; i < this->size(); ++i)
			{
				const std::string &x = this->toks[i].text;
				if (this->is_eof(i)) break;
				if (this->is_indent(i)) continue;
				if (this->is_newline(i))
				{
					if (paren_depth == 0 && bracket_depth == 0 && brace_depth == 0 && !cur.empty())
					{
						EndItem it2;
						it2.begin_tok = cur.front();
						it2.end_tok = cur.back();
						it2.is_closer = cur_is_closer;
						it2.word = cur_closer;
						items.push_back(it2);
						cur.clear();
						cur_is_closer = false;
						cur_closer.clear();
					}
					continue;
				}
				if (this->is_comment(i)) { cur.push_back(i); continue; }
				if (x == "(") ++paren_depth;
				else if (x == ")" && paren_depth > 0) --paren_depth;
				else if (x == "[") ++bracket_depth;
				else if (x == "]" && bracket_depth > 0) --bracket_depth;
				else if (x == "{") ++brace_depth;
				else if (x == "}" && brace_depth > 0) --brace_depth;

				bool at_top = (paren_depth == 0 && bracket_depth == 0 && brace_depth == 0);
				if (at_top)
				{
					if (closer_words.count(x) != 0)
					{
						if (!cur.empty())
						{
							EndItem it2;
							it2.begin_tok = cur.front();
							it2.end_tok = cur.back();
							it2.is_closer = cur_is_closer;
							it2.word = cur_closer;
							items.push_back(it2);
							cur.clear();
							cur_is_closer = false;
							cur_closer.clear();
						}
						cur.push_back(i);
						cur_is_closer = true;
						cur_closer = x;
						continue;
					}
					if (x == ";")
					{
						if (!cur.empty())
						{
							EndItem it2;
							it2.begin_tok = cur.front();
							it2.end_tok = cur.back();
							it2.is_closer = cur_is_closer;
							it2.word = cur_closer;
							items.push_back(it2);
							cur.clear();
							cur_is_closer = false;
							cur_closer.clear();
						}
						continue;
					}
					if (x == "then" || x == "do")
					{
						bool in_header = false;
						if (!cur.empty())
						{
							std::string fw = this->toks[cur.front()].text;
							bool branch_item = tc_end_is_branch(this->p, fw);
							if (x == "then")
							{
								in_header = (fw == "if" || fw == "unless" || fw == "elsif" || fw == "elseif" ||
									fw == "when" || fw == "case" || branch_item);
							}
							else // do
							{
								if (fw == "while" || fw == "until" || fw == "for" || fw == "foreach")
									in_header = true;
								else if (this->p.code == "lua" && (fw == "for" || fw == "while"))
									in_header = true;
							}
						}
						cur.push_back(i);
						if (!cur_is_closer && (x == "then" || in_header))
						{
							EndItem it2;
							it2.begin_tok = cur.front();
							it2.end_tok = cur.back();
							it2.is_closer = false;
							items.push_back(it2);
							cur.clear();
						}
						continue;
					}
					if (tc_end_is_branch(this->p, x))
					{
						if (!cur.empty())
						{
							EndItem it2;
							it2.begin_tok = cur.front();
							it2.end_tok = cur.back();
							it2.is_closer = cur_is_closer;
							it2.word = cur_closer;
							items.push_back(it2);
							cur.clear();
							cur_is_closer = false;
							cur_closer.clear();
						}
						cur.push_back(i);
						continue;
					}
					//Lua/MATLAB function: split body from `function f(...)` when tokens follow on the same line.
					if (x == ")" && paren_depth == 0 && !cur.empty() &&
						(this->p.code == "lua" || this->p.code == "matlab"))
					{
						bool has_function_kw = false;
						for (size_t q = 0; q < cur.size(); ++q)
						{
							if (this->toks[cur[q]].text == "function") { has_function_kw = true; break; }
						}
						if (has_function_kw)
						{
							cur.push_back(i);
							EndItem it2;
							it2.begin_tok = cur.front();
							it2.end_tok = cur.back();
							it2.is_closer = false;
							items.push_back(it2);
							cur.clear();
							continue;
						}
					}
				}
				cur.push_back(i);
			}
			if (!cur.empty())
			{
				EndItem it2;
				it2.begin_tok = cur.front();
				it2.end_tok = cur.back();
				it2.is_closer = cur_is_closer;
				it2.word = cur_closer;
				items.push_back(it2);
			}

			std::vector<EndBlockEntry> stack;
			for (size_t ii = 0; ii < items.size(); ++ii)
			{
				EndItem &item = items[ii];
				std::vector<int> sig;
				tree_node *parent;
				for (int k = item.begin_tok; k <= item.end_tok && k < this->size(); ++k)
				{
					if (this->is_sig(k)) sig.push_back(k);
				}
				parent = stack.empty() ? this->root : stack.back().node;
				this->emit_comments(parent, item.begin_tok, item.end_tok);
				if (sig.empty()) continue;
				{
					const std::string &first = this->toks[sig.front()].text;
					if (item.is_closer || closer_words.count(first) != 0)
					{
						if (stack.empty())
						{
							this->diag("warning", "unmatched-block-close", "unexpected '" + first + "'", sig.front(), 0);
							continue;
						}
						while (!stack.empty() && stack.back().branch)
						{
							tree_node *bn = stack.back().node;
							if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.end_tok);
							stack.pop_back();
						}
						if (!stack.empty())
						{
							tree_node *tn = stack.back().node;
							if (sig.size() > 1 && this->opt.include_expressions)
								this->parse_expr(tn, "condition", sig[1], sig.back());
							if (tn->token_begin >= 0) this->set_span(tn, tn->token_begin, item.end_tok);
							stack.pop_back();
						}
						continue;
					}
					if (tc_end_is_branch(this->p, first) || first == "else" || first == "elseif" ||
						first == "elsif" || first == "when" || first == "rescue" || first == "ensure" ||
						first == "catch" || first == "except" || first == "finally" || first == "otherwise")
					{
						while (!stack.empty() && stack.back().branch)
						{
							tree_node *bn = stack.back().node;
							if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.begin_tok - 1);
							stack.pop_back();
						}
						{
							tree_node *owner = stack.empty() ? this->root : stack.back().node;
							std::string closer = stack.empty() ? std::string("end") : stack.back().closer;
							HeaderInfo h = this->classify_header(item.begin_tok, item.end_tok, owner, false);
							h.is_branch = true;
							if (!h.valid) continue;
							if (first == "elseif" || first == "elsif" || first == "elif") h.kind = "Elif";
							else if (first == "else") h.kind = "Else";
							else if (first == "when") h.kind = "When";
							else if (first == "case") h.kind = "Case";
							else if (first == "otherwise") h.kind = "Otherwise";
							else if (first == "rescue") h.kind = "Rescue";
							else if (first == "ensure") h.kind = "Ensure";
							else if (first == "catch" || first == "except") h.kind = "Catch";
							else if (first == "finally") h.kind = "Finally";
							{
								tree_node *bn = this->materialize_header(owner, h, item.begin_tok, item.end_tok, "branch");
								if (bn != nullptr) stack.push_back(EndBlockEntry{bn, closer, true});
							}
						}
						continue;
					}
					//Ruby `do` iterator block (not a while/for header)
					int do_tok = -1;
					if (this->p.code == "ruby")
					{
						int pd = 0, bd = 0;
						for (size_t k = 0; k < sig.size(); ++k)
						{
							const std::string &x = this->toks[sig[k]].text;
							if (x == "(") ++pd;
							else if (x == ")" && pd > 0) --pd;
							else if (x == "[") ++bd;
							else if (x == "]" && bd > 0) --bd;
							if (pd == 0 && bd == 0 && x == "do") { do_tok = (int)k; break; }
						}
					}
					if (do_tok >= 0)
					{
						tree_node *block = this->new_node(parent, "Block", "", "", "block");
						std::string receiver;
						int open = sig.front();
						int close = item.end_tok;
						if (block == nullptr) continue;
						if (do_tok > 0)
						{
							receiver = this->raw_text(sig.front(), sig[(size_t)do_tok - 1]);
							this->parse_expr(block, "receiver", sig.front(), sig[(size_t)do_tok - 1]);
						}
						block->name = receiver;
						this->set_span(block, open, close);
						//block parameters |x, y|
						for (int k = do_tok + 1; k < (int)sig.size(); ++k)
						{
							if (this->toks[sig[k]].text == "|")
							{
								int e = k + 1;
								while (e < (int)sig.size() && this->toks[sig[e]].text != "|") ++e;
								std::vector<std::pair<int, int> > parts = this->split_top(
									(e > k + 1) ? sig[(size_t)k + 1] : -1,
									(e > k + 1) ? sig[(size_t)e - 1] : -1, ",");
								for (size_t q = 0; q < parts.size(); ++q)
								{
									std::string pn = this->raw_text(parts[q].first, parts[q].second);
									tree_node *pn_node = this->new_node(block, "Parameter", pn, "", "block_param");
									if (pn_node != nullptr) this->set_span(pn_node, parts[q].first, parts[q].second);
								}
								break;
							}
						}
						stack.push_back(EndBlockEntry{block, "end", false});
						continue;
					}

					HeaderInfo h = this->classify_header(item.begin_tok, item.end_tok, parent, false);
					if (!h.valid) continue;
					bool opens = false;
					std::string closer = "end";
					if (h.category == "class" || h.category == "function" ||
						(h.category == "control" && h.takes_body && h.kind != "Return" && h.kind != "Throw" &&
							h.kind != "Break" && h.kind != "Continue" && h.kind != "Pass" && h.kind != "Assert" &&
							h.kind != "Yield" && h.kind != "Delete" && h.kind != "Go" && h.kind != "Defer" &&
							h.kind != "Await" && h.kind != "Exit" && h.kind != "Goto"))
					{
						std::vector<std::string> keys;
						keys.push_back(h.keyword);
						if (h.category == "function") { keys.push_back("function"); keys.push_back("def"); }
						for (size_t q = 0; q < keys.size(); ++q)
						{
							std::map<std::string, std::string>::const_iterator bp = this->p.block_pairs.find(keys[q]);
							if (!keys[q].empty() && bp != this->p.block_pairs.end())
							{
								opens = true;
								closer = bp->second;
								break;
							}
						}
					}
					if (h.category == "function" && h.has_expr_body) opens = false;
					tree_node *node = this->materialize_header(parent, h, item.begin_tok, item.end_tok,
						(h.category == "class" || h.category == "function") ? "declaration" : "statement");
					if (node == nullptr) continue;
					if (opens) stack.push_back(EndBlockEntry{node, closer, false});
				}
			}
			if (!stack.empty())
			{
				this->diag("warning", "unclosed-block", "block opened near line " +
					std::to_string((long long)(this->root->line)) + " is not closed", this->size() - 1, 0);
				while (!stack.empty())
				{
					tree_node *n = stack.back().node;
					if (n->token_begin >= 0) this->set_span(n, n->token_begin, this->size() - 1);
					stack.pop_back();
				}
			}
		}

	}

}

namespace n_tree {

	namespace {

		struct ShellItem
		{
			int begin_tok;
			int end_tok;
			bool closer;
			bool case_end;
			std::string word;
			ShellItem() : begin_tok(-1), end_tok(-1), closer(false), case_end(false) {}
		};

		static std::string tc_upper(const std::string &s)
		{
			std::string out = s;
			if (!out.empty()) out[0] = (char)toupper((unsigned char)out[0]);
			return out;
		}

		void CodeParser::parse_shell()
		{
			std::vector<ShellItem> items;
			std::vector<int> cur;
			int paren = 0;
			int bracket = 0;
			int i;
			std::set<std::string> closer_words;
			for (std::map<std::string, std::string>::const_iterator it = this->p.block_pairs.begin();
				it != this->p.block_pairs.end(); ++it) closer_words.insert(it->second);

			auto flush_cur = [&]()
			{
				if (cur.empty()) return;
				ShellItem it2;
				it2.begin_tok = cur.front();
				it2.end_tok = cur.back();
				items.push_back(it2);
				cur.clear();
			};
			for (i = 0; i < this->size(); ++i)
			{
				const std::string &x = this->toks[i].text;
				if (this->is_eof(i)) break;
				if (this->is_indent(i) || this->is_newline(i))
				{
					if (this->is_newline(i) && paren == 0 && bracket == 0) flush_cur();
					continue;
				}
				if (this->is_comment(i)) { cur.push_back(i); continue; }
				if (x == "(") ++paren;
				else if (x == ")" && paren > 0) --paren;
				else if (x == "[") ++bracket;
				else if (x == "]" && bracket > 0) --bracket;
				if (x == ";" && paren == 0 && bracket == 0)
				{
					flush_cur();
					if (i + 1 < this->size() && this->toks[i + 1].text == ";")
					{
						ShellItem se;
						se.begin_tok = i;
						se.end_tok = i + 1;
						se.case_end = true;
						items.push_back(se);
						++i;
					}
					continue;
				}
				if (paren == 0 && bracket == 0 && (x == "fi" || x == "done" || x == "esac" || x == "}"))
				{
					flush_cur();
					ShellItem se;
					se.begin_tok = i;
					se.end_tok = i;
					se.closer = true;
					se.word = x;
					items.push_back(se);
					continue;
				}
				if (paren == 0 && bracket == 0 && (x == "then" || x == "do" || x == "elif" || x == "else") &&
					!cur.empty() == false)
				{
					//standalone then/do/elif/else: boundary tokens
				}
				if (paren == 0 && bracket == 0 && (x == "then" || x == "do" || x == "elif" || x == "else" ||
					x == "if" || x == "for" || x == "while" || x == "until" || x == "select" || x == "case"))
				{
					bool boundary = false;
					if (x == "then" || x == "do" || x == "elif" || x == "else") boundary = true;
					if (x == "if" || x == "for" || x == "while" || x == "until" || x == "select" || x == "case")
					{
						//comments/whitespace may precede; treat as boundary when not inside a command word context
						boundary = true;
					}
					if (boundary)
					{
						flush_cur();
						cur.push_back(i);
						//Collect condition/header until another shell boundary keyword, `;`, or newline.
						while (i + 1 < this->size())
						{
							const std::string &y = this->toks[i + 1].text;
							if (this->is_eof(i + 1) || this->is_newline(i + 1)) break;
							if (y == ";" && paren == 0 && bracket == 0) break;
							if (y == "then" || y == "do" || y == "elif" || y == "else" || y == "fi" ||
								y == "done" || y == "esac" || y == "}") break;
							if (this->is_comment(i + 1)) { ++i; continue; }
							if (y == "(") ++paren;
							else if (y == ")" && paren > 0) --paren;
							else if (y == "[") ++bracket;
							else if (y == "]" && bracket > 0) --bracket;
							++i;
							cur.push_back(i);
						}
						flush_cur();
						continue;
					}
				}
				cur.push_back(i);
			}
			flush_cur();

			std::vector<EndBlockEntry> stack;
			for (size_t ii = 0; ii < items.size(); ++ii)
			{
				ShellItem &item = items[ii];
				std::vector<int> sig;
				tree_node *parent;
				for (int k = item.begin_tok; k <= item.end_tok && k < this->size(); ++k)
					if (this->is_sig(k)) sig.push_back(k);
				parent = stack.empty() ? this->root : stack.back().node;
				this->emit_comments(parent, item.begin_tok, item.end_tok);
				if (item.case_end)
				{
					//`;;` closes the current case item, returning to the case node
					while (!stack.empty() && stack.back().branch)
					{
						tree_node *bn = stack.back().node;
						if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.end_tok);
						stack.pop_back();
					}
					continue;
				}
				if (sig.empty()) continue;
				{
					const std::string &first = this->toks[sig.front()].text;
					if (item.closer || closer_words.count(first) != 0)
					{
						while (!stack.empty() && stack.back().branch)
						{
							tree_node *bn = stack.back().node;
							if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.end_tok);
							stack.pop_back();
						}
						if (!stack.empty())
						{
							tree_node *tn = stack.back().node;
							if (tn->token_begin >= 0) this->set_span(tn, tn->token_begin, item.end_tok);
							stack.pop_back();
						}
						else
						{
							this->diag("warning", "unmatched-block-close", "unexpected '" + first + "'", sig.front(), 0);
						}
						continue;
					}
					if (first == "then" || first == "do") continue;
					//Case pattern on one line with its command: `a) echo a ;;`
					{
						tree_node *case_node = nullptr;
						for (int s = (int)stack.size() - 1; s >= 0; --s)
						{
							if (stack[(size_t)s].node != nullptr && stack[(size_t)s].node->kind == "Case")
							{
								case_node = stack[(size_t)s].node;
								break;
							}
						}
						if (case_node != nullptr)
						{
							int rp = -1;
							int pd = 0;
							for (size_t k = 0; k < sig.size(); ++k)
							{
								const std::string &x = this->toks[sig[k]].text;
								if (x == "(") ++pd;
								else if (x == ")")
								{
									if (pd == 0) { rp = (int)k; break; }
									--pd;
								}
							}
							if (rp >= 0 && rp < (int)sig.size())
							{
								while (!stack.empty() && stack.back().branch)
								{
									tree_node *bn = stack.back().node;
									if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.begin_tok - 1);
									stack.pop_back();
								}
								{
									std::string pat = this->raw_text(sig.front(), (rp > 0) ? sig[(size_t)rp - 1] : sig.front());
									tree_node *ci = this->new_node(case_node, "CaseItem", pat, pat, "branch");
									if (ci != nullptr)
									{
										this->set_span(ci, item.begin_tok, sig[(size_t)rp]);
										ci->set_attr("pattern", pat);
										stack.push_back(EndBlockEntry{ci, "esac", true});
										if (rp + 1 < (int)sig.size())
										{
											tree_node *cmd = this->new_node(ci, "Statement", this->toks[sig[(size_t)rp + 1]].text,
												this->raw_text(sig[(size_t)rp + 1], sig.back()), "statement");
											if (cmd != nullptr)
											{
												this->set_span(cmd, sig[(size_t)rp + 1], sig.back());
												if (this->opt.include_expressions)
													this->parse_expr(cmd, "expression", sig[(size_t)rp + 1], sig.back());
											}
										}
									}
								}
								continue;
							}
						}
					}
					//Branch clauses elif/else attach under the enclosing If.
					if (first == "elif" || first == "else")
					{
						while (!stack.empty() && stack.back().branch)
						{
							tree_node *bn = stack.back().node;
							if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.begin_tok - 1);
							stack.pop_back();
						}
						{
							tree_node *owner = stack.empty() ? this->root : stack.back().node;
							std::string closer = stack.empty() ? std::string("fi") : stack.back().closer;
							HeaderInfo h = this->classify_header(item.begin_tok, item.end_tok, owner, false);
							if (!h.valid) continue;
							h.is_branch = true;
							if (first == "else") h.kind = "Else";
							else h.kind = "Elif";
							{
								tree_node *bn = this->materialize_header(owner, h, item.begin_tok, item.end_tok, "branch");
								if (bn != nullptr) stack.push_back(EndBlockEntry{bn, closer, true});
							}
						}
						continue;
					}
					//Function shorthand: name() {
					if (sig.size() >= 3 && tc_ident_like(first) && this->toks[sig[1]].text == "(" &&
						this->toks[sig[2]].text == ")")
					{
						tree_node *fn = this->new_node(parent, "Function", first, this->raw_text(item.begin_tok, item.end_tok),
							"declaration");
						if (fn == nullptr) continue;
						fn->type_name = "function";
						this->set_span(fn, item.begin_tok, item.end_tok);
						stack.push_back(EndBlockEntry{fn, "}", false});
						continue;
					}
					//Case pattern: pattern)  (inside case)
					if (sig.back() >= 0 && this->toks[sig.back()].text == ")")
					{
						tree_node *case_node = nullptr;
						for (int s = (int)stack.size() - 1; s >= 0; --s)
						{
							if (stack[(size_t)s].node != nullptr && stack[(size_t)s].node->kind == "Case")
							{
								case_node = stack[(size_t)s].node;
								break;
							}
						}
						if (case_node != nullptr)
						{
							while (!stack.empty() && stack.back().branch)
							{
								tree_node *bn = stack.back().node;
								if (bn->token_begin >= 0) this->set_span(bn, bn->token_begin, item.begin_tok - 1);
								stack.pop_back();
							}
							{
								std::string pat = this->raw_text(sig.front(), (sig.size() >= 2) ? sig[sig.size() - 2] : sig.front());
								tree_node *ci = this->new_node(case_node, "CaseItem", pat, pat, "branch");
								if (ci == nullptr) continue;
								this->set_span(ci, item.begin_tok, item.end_tok);
								ci->set_attr("pattern", pat);
								stack.push_back(EndBlockEntry{ci, "esac", true});
							}
							continue;
						}
					}
					if (first == "source" || first == ".")
					{
						tree_node *imp = this->new_node(parent, "Import", (sig.size() > 1) ? this->toks[sig[1]].text : "",
							this->raw_text(item.begin_tok, item.end_tok), "import");
						if (imp != nullptr) this->set_span(imp, item.begin_tok, item.end_tok);
						continue;
					}
					if (first == "{")
					{
						tree_node *block = this->new_node(parent, "Block", "", "", "block");
						if (block == nullptr) continue;
						this->set_span(block, item.begin_tok, item.end_tok);
						if (sig.size() > 1)
						{
							tree_node *cmd = this->new_node(block, "Statement", this->toks[sig[1]].text,
								this->raw_text(sig[1], item.end_tok), "statement");
							if (cmd != nullptr) this->set_span(cmd, sig[1], item.end_tok);
						}
						stack.push_back(EndBlockEntry{block, "}", false});
						continue;
					}
					HeaderInfo h = this->classify_header(item.begin_tok, item.end_tok, parent, false);
					if (!h.valid) continue;
					tree_node *node = this->materialize_header(parent, h, item.begin_tok, item.end_tok);
					if (node == nullptr) continue;
					{
						std::map<std::string, std::string>::const_iterator bp = this->p.block_pairs.find(first);
						if (bp != this->p.block_pairs.end() && h.category == "control")
						{
							stack.push_back(EndBlockEntry{node, bp->second, false});
						}
						else if (h.category == "function")
						{
							std::map<std::string, std::string>::const_iterator fp = this->p.block_pairs.find("function");
							if (fp != this->p.block_pairs.end())
								stack.push_back(EndBlockEntry{node, fp->second, false});
						}
					}
				}
			}
			if (!stack.empty())
			{
				this->diag("warning", "unclosed-block", "shell block is not closed", this->size() - 1, 0);
				while (!stack.empty())
				{
					tree_node *n = stack.back().node;
					if (n != nullptr && n->token_begin >= 0) this->set_span(n, n->token_begin, this->size() - 1);
					stack.pop_back();
				}
			}
		}

	}

}

namespace n_tree {

	namespace {

		static bool tc_sql_clause_word(const std::string &w)
		{
			std::string l = tc_lower(w);
			return l == "select" || l == "from" || l == "where" || l == "group" || l == "order" ||
				l == "having" || l == "limit" || l == "offset" || l == "join" || l == "inner" ||
				l == "left" || l == "right" || l == "full" || l == "outer" || l == "on" ||
				l == "union" || l == "insert" || l == "into" || l == "values" || l == "update" ||
				l == "set" || l == "delete" || l == "create" || l == "alter" || l == "drop" ||
				l == "with" || l == "returning" || l == "using";
		}

		static std::string tc_sql_statement_kind(const std::string &w)
		{
			std::string l = tc_lower(w);
			if (l == "select") return "Select";
			if (l == "insert" || l == "replace") return "Insert";
			if (l == "update") return "Update";
			if (l == "delete") return "Delete";
			if (l == "create") return "Create";
			if (l == "alter") return "Alter";
			if (l == "drop") return "Drop";
			if (l == "with") return "With";
			if (l == "begin") return "Begin";
			if (l == "commit") return "Commit";
			if (l == "rollback") return "Rollback";
			if (l == "grant") return "Grant";
			if (l == "revoke") return "Revoke";
			if (l == "explain") return "Explain";
			if (l == "use") return "Use";
			if (l == "show") return "Show";
			if (l == "describe" || l == "desc") return "Describe";
			if (l == "truncate") return "Truncate";
			if (l == "merge") return "Merge";
			return "Statement";
		}

		void CodeParser::parse_sql()
		{
			std::vector<std::pair<int, int> > statements;
			std::vector<int> cur;
			int i;

			for (i = 0; i < this->size(); ++i)
			{
				const std::string &x = this->toks[i].text;
				if (this->is_eof(i)) break;
				if (this->is_newline(i) || this->is_indent(i)) continue;
				if (this->is_comment(i)) { cur.push_back(i); continue; }
				if (x == ";")
				{
					if (!cur.empty()) { statements.push_back(std::make_pair(cur.front(), cur.back())); cur.clear(); }
					continue;
				}
				cur.push_back(i);
			}
			if (!cur.empty()) statements.push_back(std::make_pair(cur.front(), cur.back()));

			for (size_t si = 0; si < statements.size(); ++si)
			{
				std::vector<int> sig;
				for (int k = statements[si].first; k <= statements[si].second && k < this->size(); ++k)
					if (this->is_sig(k)) sig.push_back(k);
				this->emit_comments(this->root, statements[si].first, statements[si].second);
				if (sig.empty()) continue;
				{
					const std::string &first = this->toks[sig.front()].text;
					std::string kind = tc_sql_statement_kind(first);
					std::string name = first;
					tree_node *stmt;
					std::vector<std::string> clauses;
					std::vector<int> clause_starts;
					int depth = 0;

					//Name of the main object (table/view/index/...) where obvious.
					if (kind == "Update" && sig.size() >= 2 && tc_ident_like(this->toks[sig[1]].text))
						name = this->toks[sig[1]].text;
					else
					for (size_t k = 1; k < sig.size(); ++k)
					{
						std::string x = tc_lower(this->toks[sig[k]].text);
						std::string prev = tc_lower(this->toks[sig[k - 1]].text);
						if (x == "into" || x == "update" || x == "from" || x == "table" || x == "view" ||
							x == "index" || x == "schema" || x == "database" || x == "function" ||
							x == "procedure" || x == "trigger" || x == "type")
						{
							if (k + 1 < sig.size())
							{
								std::string nx = this->toks[sig[k + 1]].text;
								if (tc_ident_like(nx) || nx[0] == '"' || nx[0] == '`')
								{
									name = tc_unquote(nx);
									if (x == "from" && kind != "Select" && kind != "Delete") continue;
									if (x == "update" && kind != "Update") continue;
									break;
								}
							}
						}
						(void)prev;
					}
					stmt = this->new_node(this->root, kind, name, this->raw_text(sig.front(), sig.back()), "statement");
					if (stmt == nullptr) continue;
					stmt->type_name = kind;
					stmt->set_attr("keyword", first);
					this->set_span(stmt, sig.front(), sig.back());

					//Top-level clause boundaries and CREATE TABLE columns.
					for (size_t k = 0; k < sig.size(); ++k)
					{
						const std::string &x = this->toks[sig[k]].text;
						if (x == "(" || x == "[") ++depth;
						else if (x == ")" || x == "]") { if (depth > 0) --depth; }
						if (depth == 0 && tc_sql_clause_word(x)) clause_starts.push_back(sig[k]);
					}
					if (clause_starts.empty()) clause_starts.push_back(sig.front());
					for (size_t c = 0; c < clause_starts.size(); ++c)
					{
						int cb = clause_starts[c];
						int ce = (c + 1 < clause_starts.size()) ? clause_starts[c + 1] - 1 : sig.back();
						std::string cw = tc_upper(this->toks[cb].text);
						tree_node *cl = this->new_node(stmt, "Clause", cw, this->raw_text(cb, ce), "clause");
						if (cl == nullptr) continue;
						this->set_span(cl, cb, ce);
						cl->set_attr("keyword", cw);
						if (this->opt.include_expressions)
						{
							int eb = this->next_sig(cb + 1, ce);
							if (eb >= 0) this->parse_expr(cl, "expression", eb, ce);
						}
						if (c == 0 && (kind == "Create" || kind == "Alter"))
						{
							//Column definitions inside the first top-level (...) after the object name.
							int po = -1;
							int d2 = 0;
							for (int k = cb; k <= ce && k < this->size(); ++k)
							{
								if (this->toks[k].text == "(") { if (d2 == 0) { po = k; } ++d2; }
								else if (this->toks[k].text == ")" && d2 > 0) { --d2; if (d2 == 0 && po >= 0) { int pc = k; std::vector<std::pair<int, int> > cols = this->split_top(po + 1, pc, ","); for (size_t q = 0; q < cols.size(); ++q) { std::vector<int> ct = this->sig_indices(cols[q].first, cols[q].second); if (ct.empty()) continue; tree_node *col = this->new_node(stmt, "Column", this->toks[ct.front()].text, this->raw_text(cols[q].first, cols[q].second), "column"); if (col == nullptr) continue; this->set_span(col, cols[q].first, cols[q].second); { std::vector<std::string> ty; for (size_t z = 1; z < ct.size(); ++z) { std::string zz = tc_lower(this->toks[ct[z]].text); if (zz == "not" || zz == "null" || zz == "primary" || zz == "key" || zz == "default" || zz == "unique" || zz == "references" || zz == "check" || zz == "constraint") break; ty.push_back(this->toks[ct[z]].text); } col->type_name = tc_trim(tc_join(ty, " ")); } } po = -1; break; } }
							}
						}
					}
				}
			}
		}

	}

}

namespace n_tree {

	static bool tc_read_file(const std::string &path, std::string &out, std::string *error)
	{
		std::ifstream in(path.c_str(), std::ios::binary);
		char buf[8192];
		if (error) error->clear();
		if (!in.is_open())
		{
			if (error) *error = "cannot open source file: " + path;
			return false;
		}
		out.clear();
		while (in.read(buf, sizeof(buf)) || in.gcount() > 0) out.append(buf, (size_t)in.gcount());
		if (in.bad())
		{
			if (error) *error = "read error: " + path;
			return false;
		}
		in.close();
		return true;
	}

	static std::string tc_first_line(const std::string &text)
	{
		size_t nl = text.find('\n');
		std::string line = (nl == std::string::npos) ? text : text.substr(0, nl);
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		return line;
	}

	static int tc_build_impl(Ctree &out, const CtreeCodeProfile &prof, bool known_profile,
		const std::string &requested_language, const std::vector<CtreeToken> &tokens,
		const std::vector<CtreeDiagnostic> &diagnostics, const std::string &source,
		const std::string &source_path, const CtreeBuildOptions &opt)
	{
		CodeParser parser(out, prof, tokens, opt, known_profile ? prof.code : requested_language);
		std::string root_name = opt.root_name;

		out.clear();
		out.kind = "CodeTree";
		out.language = known_profile ? prof.code : (requested_language.empty() ? "generic" : requested_language);
		out.source_path = source_path;
		out.source_text = source;
		out.tokens = tokens;
		out.diagnostics = diagnostics;
		if (root_name.empty()) root_name = source_path.empty() ? "module" : tc_basename(source_path);
		out.name = root_name;
		out.alias = "code_tree";
		out.attrs["language"] = out.language;
		out.attrs["family"] = prof.family;
		out.attrs["profile"] = prof.code;
		if (!source_path.empty()) out.attrs["source_path"] = source_path;
		out.attrs["source_bytes"] = std::to_string((unsigned long long)source.size());
		out.attrs["line_count"] = std::to_string((long long)std::count(source.begin(), source.end(), '\n') + 1);
		out.attrs["token_count"] = std::to_string((long long)tokens.size());
		if (!known_profile)
		{
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "unknown-language";
			d.message = "no language profile for '" + requested_language +
				"'; built a generic token/block tree (no guessed declarations)";
			d.line = 1;
			d.col = 1;
			out.diagnostics.push_back(d);
			out.attrs["unknown_language"] = "1";
		}
		parser.root = parser.new_node(nullptr, "Module", root_name, source_path, "root");
		if (parser.root == nullptr) return -1;
		parser.root->set_attr("language", out.language);
		parser.root->set_attr("family", prof.family);
		parser.root->set_attr("profile", prof.code);
		if (!source_path.empty()) parser.root->set_attr("source_path", source_path);
		if (prof.family == "indent") parser.parse_indent();
		else if (prof.family == "end") parser.parse_end();
		else if (prof.family == "shell") parser.parse_shell();
		else if (prof.family == "statement") parser.parse_sql();
		else parser.parse_brace();
		if (!tokens.empty())
		{
			parser.set_span(parser.root, 0, (int)tokens.size() - 1);
		}
		if (parser.limit_hit) out.attrs["truncated"] = "1";
		return 0;
	}

	Ctree_code_builder::Ctree_code_builder()
	{
		this->my_init();
		this->load_profiles();
	}

	Ctree_code_builder::~Ctree_code_builder()
	{
	}

	int Ctree_code_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_code_builder";
		this->alias = "tree_code";
		return 0;
	}

	int Ctree_code_builder::load_profiles(const std::string &path)
	{
		int rc;
		this->last_error.clear();
		if (!path.empty()) rc = this->profiles.load_file(path);
		else rc = this->profiles.load_default();
		this->profile_path = this->profiles.loaded_path;
		if (rc != 0) this->last_error = this->profiles.error;
		return rc;
	}

	std::vector<std::string> Ctree_code_builder::languages() const
	{
		return this->profiles.codes();
	}

	bool Ctree_code_builder::supports(const std::string &language) const
	{
		CtreeCodeProfile p;
		if (this->profiles.find(language, p) == 0) return true;
		std::string l = tc_lower(language);
		return l.empty() || l == "generic" || l == "plain";
	}

	std::string Ctree_code_builder::detect_language(const std::string &path, const std::string &content,
		const std::string &explicit_language) const
	{
		CtreeCodeProfile p;
		if (!explicit_language.empty())
		{
			if (this->profiles.find(explicit_language, p) == 0) return p.code;
			return explicit_language;
		}
		if (!path.empty())
		{
			std::string ext = tc_extension(path);
			if (!ext.empty() && this->profiles.find_by_extension(ext, p) == 0) return p.code;
		}
		if (!content.empty())
		{
			std::string first = tc_first_line(content);
			if (first.size() >= 2 && first[0] == '#' && first[1] == '!')
			{
				std::string l = tc_lower(first);
				if (l.find("python") != std::string::npos) return "py";
				if (l.find("bash") != std::string::npos || l.find("zsh") != std::string::npos ||
					l.find("ksh") != std::string::npos || l.find("/sh") != std::string::npos ||
					l.find(" sh") != std::string::npos) return "sh";
				if (l.find("ruby") != std::string::npos) return "ruby";
				if (l.find("perl") != std::string::npos) return "perl";
				if (l.find("lua") != std::string::npos) return "lua";
				if (l.find("node") != std::string::npos) return "js";
				if (l.find("rscript") != std::string::npos) return "r";
				if (l.find("php") != std::string::npos) return "php";
			}
			if (content.compare(0, 5, "<?php") == 0) return "php";
		}
		return "generic";
	}

	int Ctree_code_builder::tokenize_text(const std::string &source, const std::string &language,
		std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics)
	{
		CtreeCodeProfile prof;
		std::string lang = language;
		if (this->profiles.list.empty() && !this->profiles.loaded) this->load_profiles();
		if (lang.empty()) lang = "generic";
		if (this->profiles.find(lang, prof) != 0)
		{
			prof = CtreeCodeProfiles::generic_profile();
			if (tc_lower(lang) != "generic" && tc_lower(lang) != "plain")
			{
				CtreeDiagnostic d;
				d.severity = "warning";
				d.code = "unknown-language";
				d.message = "no tokenizer profile for '" + language + "'; using generic tokenizer";
				d.line = 1;
				d.col = 1;
				diagnostics.push_back(d);
			}
		}
		return ctree_code_tokenize(source, prof, tokens, diagnostics);
	}

	int Ctree_code_builder::tokenize_file(const std::string &path, const std::string &language,
		std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics, std::string *error)
	{
		std::string source;
		std::string lang = language;
		if (!tc_read_file(path, source, error)) return -1;
		if (lang.empty()) lang = this->detect_language(path, source, "");
		return this->tokenize_text(source, lang, tokens, diagnostics);
	}

	int Ctree_code_builder::build_tokens(Ctree &out, const std::vector<CtreeToken> &tokens,
		const std::string &language, const CtreeBuildOptions &opt)
	{
		CtreeCodeProfile prof;
		std::string lang = language.empty() ? "generic" : language;
		bool known = (this->profiles.find(lang, prof) == 0);
		std::vector<CtreeDiagnostic> diags;
		if (!known)
		{
			prof = CtreeCodeProfiles::generic_profile();
		}
		else if (this->profiles.list.empty())
		{
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "profile-data-missing";
			d.message = "tree language profile data not loaded; using generic profile";
			d.line = 1;
			d.col = 1;
			diags.push_back(d);
		}
		return tc_build_impl(out, prof, known, lang, tokens, diags, std::string(), std::string(), opt);
	}

	int Ctree_code_builder::build_text(Ctree &out, const std::string &source, const std::string &language,
		const CtreeBuildOptions &opt)
	{
		CtreeCodeProfile prof;
		std::vector<CtreeToken> tokens;
		std::vector<CtreeDiagnostic> diagnostics;
		std::string lang = language;

		this->last_error.clear();
		if (!opt.language.empty() && language.empty()) lang = opt.language;
		if (lang.empty())
		{
			lang = this->detect_language("", source, "");
			if (lang == "generic" && !source.empty())
			{
				CtreeDiagnostic d;
				d.severity = "warning";
				d.code = "unknown-language";
				d.message = "no language profile matched the source; built a generic token/block tree (no guessed declarations)";
				d.line = 1;
				d.col = 1;
				diagnostics.push_back(d);
			}
		}
		else
		{
			CtreeCodeProfile resolved;
			if (this->profiles.find(lang, resolved) == 0) lang = resolved.code;
		}
		bool known = (this->profiles.find(lang, prof) == 0);
		if (!known) prof = CtreeCodeProfiles::generic_profile();
		this->tokenize_text(source, lang, tokens, diagnostics);
		if (!known && this->profiles.list.empty())
		{
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "profile-data-missing";
			d.message = "tree language profile data not loaded; set IWANT_TREE_PROFILE or run from the repository root";
			d.line = 1;
			d.col = 1;
			diagnostics.push_back(d);
		}
		return tc_build_impl(out, prof, known, lang, tokens, diagnostics, source, std::string(), opt);
	}

	int Ctree_code_builder::build(Ctree &out, const std::string &path, const std::string &language,
		const CtreeBuildOptions &opt)
	{
		CtreeCodeProfile prof;
		std::vector<CtreeToken> tokens;
		std::vector<CtreeDiagnostic> diagnostics;
		std::string source;
		std::string lang;
		bool known;

		this->last_error.clear();
		if (!tc_read_file(path, source, &this->last_error))
		{
			out.clear();
			out.kind = "CodeTree";
			out.source_path = path;
			{
				CtreeDiagnostic d;
				d.severity = "error";
				d.code = "io-error";
				d.message = this->last_error;
				out.diagnostics.push_back(d);
			}
			return -1;
		}
		lang = this->detect_language(path, source, language.empty() ? opt.language : language);
		if (lang == "generic" && language.empty() && opt.language.empty())
		{
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "unknown-language";
			d.message = "no language profile matched the file extension/shebang; built a generic token/block tree (no guessed declarations)";
			d.line = 1;
			d.col = 1;
			diagnostics.push_back(d);
		}
		known = (this->profiles.find(lang, prof) == 0);
		if (!known) prof = CtreeCodeProfiles::generic_profile();
		this->tokenize_text(source, lang, tokens, diagnostics);
		if (!known && this->profiles.list.empty())
		{
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "profile-data-missing";
			d.message = "tree language profile data not loaded; using generic profile";
			d.line = 1;
			d.col = 1;
			diagnostics.push_back(d);
		}
		return tc_build_impl(out, prof, known, lang, tokens, diagnostics, source, path, opt);
	}

	int Ctree_code_builder::build_from_code_tree_json(Ctree &out, const std::string &legacy_json,
		const CtreeBuildOptions &opt)
	{
		std::string err;
		int rc;
		(void)opt;
		rc = out.from_json(legacy_json, &err);
		if (rc != 0) this->last_error = err;
		return rc;
	}

}

using namespace n_tree;

#ifndef TREE_CODE_TEST
#define TREE_CODE_TEST 0//1
#endif

#if TREE_CODE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	Ctree_code_builder builder;
	Ctree tree;
	if (argc > 1) builder.build(tree, argv[1]);
	std::cout << tree.to_text();
	return 0;
}
#endif
