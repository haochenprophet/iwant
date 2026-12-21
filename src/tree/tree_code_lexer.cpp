#include "tree_code_lexer.h"

#include <ctype.h>
#include <string.h>

namespace n_tree {

	class CtreeCodeLexerImpl
	{
	public:
		const std::string &src;
		const CtreeCodeProfile &profile;
		std::vector<CtreeToken> &tokens;
		std::vector<CtreeDiagnostic> &diagnostics;
		int max_tokens;
		size_t i;
		int line;
		int col;
		bool at_line_start;
		bool line_has_token;
		bool overflow;
		std::vector<int> indent_stack;
		int bracket_depth;
		const char *ops[64];
		int op_count;
	public:
		CtreeCodeLexerImpl(const std::string &s, const CtreeCodeProfile &p,
			std::vector<CtreeToken> &t, std::vector<CtreeDiagnostic> &d, int m)
			: src(s), profile(p), tokens(t), diagnostics(d), max_tokens(m), i(0), line(1), col(1),
			at_line_start(true), line_has_token(false), overflow(false), bracket_depth(0)
		{
			this->op_count = 0;
			this->init_ops();
			this->indent_stack.push_back(0);
		}

		void init_ops()
		{
			static const char *list[] = {
				">>>=", "<<=", ">>=", "===", "!==", "<=>", "..=", "...", "**=", "&&=", "||=", "?\?=",
				"=>", "->", "<-", "::", ":=", "==", "!=", "<=", ">=", "&&", "||", "++", "--", "+=", "-=",
				"*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "**", "//", "??", "?.", "|>", "=~", "!~",
				"<>", "->", "::", "..", "+", "-", "*", "/", "%", "<", ">", "=", "!", "&", "|", "^", "~",
				nullptr
			};
			for (int k = 0; list[k] && this->op_count < 64; ++k) this->ops[this->op_count++] = list[k];
		}

		CtreeToken make_token(int kind, size_t start, int sl, int sc, int el, int ec)
		{
			CtreeToken t;
			t.kind = kind;
			t.text = this->src.substr(start, this->i - start);
			t.line = sl;
			t.col = sc;
			t.end_line = el;
			t.end_col = ec;
			t.offset = start;
			t.length = this->i - start;
			return t;
		}

		void push(int kind, size_t start, int sl, int sc)
		{
			CtreeToken t = this->make_token(kind, start, sl, sc, this->line, this->col);
			if (this->max_tokens > 0 && (int)this->tokens.size() >= this->max_tokens)
			{
				this->overflow = true;
				return;
			}
			this->tokens.push_back(t);
			if (kind == (int)CtreeTokenKind::newline) this->line_has_token = false;
			else if (kind != (int)CtreeTokenKind::indent && kind != (int)CtreeTokenKind::dedent &&
				kind != (int)CtreeTokenKind::eof) this->line_has_token = true;
		}

		void diag(const char *severity, const char *code, const std::string &message, int sl, int sc, size_t off, size_t len)
		{
			CtreeDiagnostic d;
			d.severity = severity;
			d.code = code;
			d.message = message;
			d.line = sl;
			d.col = sc;
			d.offset = off;
			d.length = len;
			this->diagnostics.push_back(d);
		}

		char at(size_t pos) const
		{
			return (pos < this->src.size()) ? this->src[pos] : '\0';
		}

		bool starts(const char *word) const
		{
			size_t n = strlen(word);
			return this->i + n <= this->src.size() && this->src.compare(this->i, n, word) == 0;
		}

		void advance_one()
		{
			if (this->i >= this->src.size()) return;
			char c = this->src[this->i++];
			if (c == '\n') { ++this->line; this->col = 1; }
			else ++this->col;
		}

		bool ident_start(char c) const
		{
			unsigned char u = (unsigned char)c;
			if (isalpha(u) || c == '_' || u >= 0x80) return true;
			if (c == '$' && this->profile.prefix_chars.count("$") == 0) return true;
			return false;
		}

		bool ident_char(char c) const
		{
			unsigned char u = (unsigned char)c;
			if (isalnum(u) || c == '_' || u >= 0x80) return true;
			if (c == '$' && this->profile.prefix_chars.count("$") == 0) return true;
			return false;
		}

		bool is_prefix(char c) const
		{
			std::string s(1, c);
			return this->profile.prefix_chars.count(s) != 0;
		}

		bool is_quote_enabled(char q) const
		{
			if (q == '"') return this->profile.double_string;
			if (q == '\'') return this->profile.single_string;
			if (q == '`') return this->profile.backtick_string;
			return false;
		}

		void consume_newline()
		{
			if (this->at(this->i) == '\r' && this->at(this->i + 1) == '\n')
			{
				this->i += 2;
				++this->line;
				this->col = 1;
			}
			else if (this->at(this->i) == '\n')
			{
				++this->i;
				++this->line;
				this->col = 1;
			}
			else if (this->at(this->i) == '\r')
			{
				++this->i;
				++this->line;
				this->col = 1;
			}
		}

		void scan_line_comment(const char *prefix)
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			size_t n = strlen(prefix);
			for (size_t k = 0; k < n; ++k) this->advance_one();
			while (this->i < this->src.size() && this->at(this->i) != '\n' && this->at(this->i) != '\r') this->advance_one();
			this->push((int)CtreeTokenKind::comment, start, sl, sc);
		}

		void scan_block_comment(const char *open, const char *close)
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			size_t on = strlen(open);
			size_t cn = strlen(close);
			for (size_t k = 0; k < on; ++k) this->advance_one();
			bool closed = false;
			while (this->i < this->src.size())
			{
				if (this->i + cn <= this->src.size() && this->src.compare(this->i, cn, close) == 0)
				{
					for (size_t k = 0; k < cn; ++k) this->advance_one();
					closed = true;
					break;
				}
				this->advance_one();
			}
			this->push((int)CtreeTokenKind::comment, start, sl, sc);
			if (!closed) this->diag("warning", "unterminated-comment", std::string("unterminated block comment starting with ") + open,
				sl, sc, start, this->i - start);
		}

		void scan_lua_long_bracket(bool is_comment)
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			int level = 0;
			//caller ensured src[i] == '['
			this->advance_one();
			while (this->at(this->i) == '=') { ++level; this->advance_one(); }
			if (this->at(this->i) == '[') this->advance_one();
			bool closed = false;
			while (this->i < this->src.size())
			{
				if (this->at(this->i) == ']')
				{
					size_t j = this->i + 1;
					int eq = 0;
					while (j < this->src.size() && this->src[j] == '=') { ++eq; ++j; }
					if (eq == level && j < this->src.size() && this->src[j] == ']')
					{
						while (this->i <= j) this->advance_one();
						closed = true;
						break;
					}
				}
				this->advance_one();
			}
			this->push(is_comment ? (int)CtreeTokenKind::comment : (int)CtreeTokenKind::string, start, sl, sc);
			if (!closed) this->diag("warning", "unterminated-string", "unterminated Lua long bracket", sl, sc, start, this->i - start);
		}

		void scan_string(char quote, bool triple, bool prefix_at)
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			bool closed = false;
			int qcount = triple ? 3 : 1;

			if (prefix_at) this->advance_one();
			for (int k = 0; k < qcount; ++k) this->advance_one();
			while (this->i < this->src.size())
			{
				char c = this->at(this->i);
				if (c == '\\')
				{
					this->advance_one();
					if (this->i < this->src.size()) this->advance_one();
					continue;
				}
				if (triple)
				{
					if (c == quote && this->at(this->i + 1) == quote && this->at(this->i + 2) == quote)
					{
						for (int k = 0; k < 3; ++k) this->advance_one();
						closed = true;
						break;
					}
					this->advance_one();
					continue;
				}
				if (c == quote)
				{
					this->advance_one();
					closed = true;
					break;
				}
				if (c == '\n' || c == '\r') break;
				this->advance_one();
			}
			this->push((int)CtreeTokenKind::string, start, sl, sc);
			if (!closed)
			{
				this->diag("warning", "unterminated-string", std::string("unterminated string literal starting with ") + quote,
					sl, sc, start, this->i - start);
			}
		}

		void scan_backtick_identifier()
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			this->advance_one();
			bool closed = false;
			while (this->i < this->src.size())
			{
				if (this->at(this->i) == '`') { this->advance_one(); closed = true; break; }
				if (this->at(this->i) == '\n' || this->at(this->i) == '\r') break;
				this->advance_one();
			}
			this->push((int)CtreeTokenKind::identifier, start, sl, sc);
			if (!closed) this->diag("warning", "unterminated-string", "unterminated backtick identifier", sl, sc, start, this->i - start);
		}

		bool scan_ruby_begin_comment()
		{
			if (!this->profile.ruby_begin_comment) return false;
			if (this->line_has_token) return false;
			if (!this->starts("=begin")) return false;
			char after = this->at(this->i + 6);
			if (after != '\0' && !isspace((unsigned char)after)) return false;
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			bool closed = false;
			while (this->i < this->src.size())
			{
				size_t line_start = this->i;
				while (this->i < this->src.size() && this->at(this->i) != '\n' && this->at(this->i) != '\r') this->advance_one();
				std::string text = this->src.substr(line_start, this->i - line_start);
				if (text.compare(0, 6, "=end") == 0 && (text.size() == 4 || isspace((unsigned char)text[4])))
				{
					closed = true;
					this->consume_newline();
					break;
				}
				this->consume_newline();
			}
			this->push((int)CtreeTokenKind::comment, start, sl, sc);
			if (!closed) this->diag("warning", "unterminated-comment", "unterminated Ruby =begin comment", sl, sc, start, this->i - start);
			return true;
		}

		void scan_number()
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			while (this->i < this->src.size())
			{
				char c = this->at(this->i);
				if (isalnum((unsigned char)c) || c == '_' || c == '.')
				{
					if ((c == 'e' || c == 'E') && (this->at(this->i + 1) == '+' || this->at(this->i + 1) == '-'))
					{
						this->advance_one();
						this->advance_one();
						continue;
					}
					this->advance_one();
					continue;
				}
				break;
			}
			this->push((int)CtreeTokenKind::number, start, sl, sc);
		}

		void scan_ident_or_keyword()
		{
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			while (this->i < this->src.size() && this->ident_char(this->at(this->i))) this->advance_one();
			std::string text = this->src.substr(start, this->i - start);
			this->push(this->profile.is_keyword(text) ? (int)CtreeTokenKind::keyword : (int)CtreeTokenKind::identifier, start, sl, sc);
		}

		bool scan_prefixed_token()
		{
			char c = this->at(this->i);
			if (!this->is_prefix(c)) return false;
			//ObjC @"..." literal
			if (c == '@' && this->profile.objc_at_string && this->at(this->i + 1) == '"')
			{
				this->scan_string('"', false, true);
				return true;
			}
			//Ruby @@classvar / @@methodvar
			size_t pos = this->i + 1;
			int prefix_count = 1;
			if (c == '@' && this->at(pos) == '@') { ++pos; ++prefix_count; }
			if (!this->ident_start(this->at(pos))) return false;
			size_t start = this->i;
			int sl = this->line;
			int sc = this->col;
			for (int k = 0; k < prefix_count; ++k) this->advance_one();
			while (this->i < this->src.size() && this->ident_char(this->at(this->i))) this->advance_one();
			std::string text = this->src.substr(start, this->i - start);
			this->push(this->profile.is_keyword(text) ? (int)CtreeTokenKind::keyword : (int)CtreeTokenKind::identifier, start, sl, sc);
			return true;
		}

		bool try_operator()
		{
			for (int k = 0; k < this->op_count; ++k)
			{
				size_t n = strlen(this->ops[k]);
				if (this->i + n <= this->src.size() && this->src.compare(this->i, n, this->ops[k]) == 0)
				{
					size_t start = this->i;
					int sl = this->line;
					int sc = this->col;
					for (size_t q = 0; q < n; ++q) this->advance_one();
					this->push((int)CtreeTokenKind::operator_, start, sl, sc);
					return true;
				}
			}
			return false;
		}

		void emit_indents_for_line()
		{
			int indent = 0;
			while (this->i < this->src.size())
			{
				char c = this->at(this->i);
				if (c == ' ') { ++indent; this->advance_one(); }
				else if (c == '\t') { indent = (indent / 8 + 1) * 8; this->advance_one(); }
				else break;
			}
			char c = this->at(this->i);
			if (c == '\0')
			{
				while (this->indent_stack.size() > 1)
				{
					this->indent_stack.pop_back();
					this->push((int)CtreeTokenKind::dedent, this->i, this->line, this->col);
				}
				this->at_line_start = false;
				return;
			}
			if (c == '\n' || c == '\r')
			{
				this->consume_newline();
				this->push((int)CtreeTokenKind::newline, this->i, this->line, this->col);
				this->at_line_start = true;
				return;
			}
			if (c == '#' || (c == '=' && this->profile.ruby_begin_comment))
			{
				//comment-only line: emit comment at current indentation, do not alter indent stack
				if (c == '=' && this->scan_ruby_begin_comment()) { this->at_line_start = true; return; }
				this->scan_line_comment("#");
				this->at_line_start = true;
				return;
			}
			if (indent > this->indent_stack.back())
			{
				this->indent_stack.push_back(indent);
				this->push((int)CtreeTokenKind::indent, this->i, this->line, this->col);
			}
			else if (indent < this->indent_stack.back())
			{
				while (this->indent_stack.size() > 1 && this->indent_stack.back() > indent)
				{
					this->indent_stack.pop_back();
					this->push((int)CtreeTokenKind::dedent, this->i, this->line, this->col);
				}
				if (this->indent_stack.back() != indent)
				{
					this->diag("warning", "bad-indent", "indentation does not match any enclosing block", this->line, this->col, this->i, 0);
				}
			}
			this->at_line_start = false;
		}

		int run()
		{
			while (this->i < this->src.size())
			{
				char c = this->at(this->i);

				if (this->profile.family == "indent" && this->at_line_start)
				{
					this->emit_indents_for_line();
					if (this->i >= this->src.size()) break;
					continue;
				}

				if (c == ' ' || c == '\t' || c == '\f' || c == '\v')
				{
					this->advance_one();
					continue;
				}
				if (c == '\r' || c == '\n')
				{
					size_t start = this->i;
					int sl = this->line;
					int sc = this->col;
					this->consume_newline();
					if (this->profile.family == "indent" && this->bracket_depth > 0)
					{
						//implicit line continuation inside brackets
						continue;
					}
					this->push((int)CtreeTokenKind::newline, start, sl, sc);
					if (this->profile.family == "indent") this->at_line_start = true;
					continue;
				}
				if (c == '\\' && (this->at(this->i + 1) == '\n' || this->at(this->i + 1) == '\r'))
				{
					this->advance_one();
					this->consume_newline();
					continue;
				}

				//Ruby =begin block comment at start of a line
				if (!this->line_has_token && this->scan_ruby_begin_comment()) continue;

				if (this->profile.code == "php" && (this->starts("<?php") || this->starts("<?=") || this->starts("?>")))
				{
					size_t start = this->i;
					int sl = this->line;
					int sc = this->col;
					if (this->starts("<?php"))
					{
						for (int k = 0; k < 5; ++k) this->advance_one();
					}
					else if (this->starts("<?="))
					{
						for (int k = 0; k < 3; ++k) this->advance_one();
					}
					else
					{
						this->advance_one();
						this->advance_one();
					}
					this->push((int)CtreeTokenKind::keyword, start, sl, sc);
					continue;
				}

				//comments
				if (this->profile.hash_comment && c == '#') { this->scan_line_comment("#"); continue; }
				if (this->profile.slash_comment && c == '/' && this->at(this->i + 1) == '/') { this->scan_line_comment("//"); continue; }
				if (this->profile.star_comment && c == '/' && this->at(this->i + 1) == '*') { this->scan_block_comment("/*", "*/"); continue; }
				if (this->profile.dash_comment && c == '-' && this->at(this->i + 1) == '-')
				{
					size_t start = this->i;
					int sl = this->line;
					int sc = this->col;
					this->advance_one();
					this->advance_one();
					//Lua long comment --[=[ ... ]=]
					if (this->profile.lua_long_string && this->at(this->i) == '[')
					{
						size_t j = this->i + 1;
						while (j < this->src.size() && this->src[j] == '=') ++j;
						if (j < this->src.size() && this->src[j] == '[')
						{
							this->scan_lua_long_bracket(true);
							continue;
						}
					}
					while (this->i < this->src.size() && this->at(this->i) != '\n' && this->at(this->i) != '\r') this->advance_one();
					this->push((int)CtreeTokenKind::comment, start, sl, sc);
					continue;
				}
				if (this->profile.percent_comment && c == '%')
				{
					//MATLAB %{ ... %} block comment
					if (!this->line_has_token)
					{
						size_t j = this->i + 1;
						while (j < this->src.size() && (this->src[j] == ' ' || this->src[j] == '\t')) ++j;
						if (j < this->src.size() && this->src[j] == '{')
						{
							size_t start = this->i;
							int sl = this->line;
							int sc = this->col;
							//consume to end of line
							while (this->i < this->src.size() && this->at(this->i) != '\n' && this->at(this->i) != '\r') this->advance_one();
							this->consume_newline();
							bool closed = false;
							while (this->i < this->src.size())
							{
								size_t ls = this->i;
								while (this->i < this->src.size() && this->at(this->i) != '\n' && this->at(this->i) != '\r') this->advance_one();
								std::string text = this->src.substr(ls, this->i - ls);
								size_t p = 0;
								while (p < text.size() && (text[p] == ' ' || text[p] == '\t')) ++p;
								if (p + 1 < text.size() && text[p] == '%' && text[p + 1] == '}')
								{
									closed = true;
									this->consume_newline();
									break;
								}
								this->consume_newline();
							}
							this->push((int)CtreeTokenKind::comment, start, sl, sc);
							if (!closed) this->diag("warning", "unterminated-comment", "unterminated MATLAB %{ comment", sl, sc, start, this->i - start);
							continue;
						}
					}
					this->scan_line_comment("%");
					continue;
				}

				//strings
				if (c == '"' || c == '\'')
				{
					if (!this->is_quote_enabled(c))
					{
						//some languages use single quotes for other purposes; treat as operator/punct
					}
					else
					{
						bool triple = this->profile.triple_string && this->at(this->i + 1) == c && this->at(this->i + 2) == c;
						this->scan_string(c, triple, false);
						continue;
					}
				}
				if (c == '`')
				{
					if (this->profile.backtick_string) { this->scan_string('`', false, false); continue; }
					this->scan_backtick_identifier();
					continue;
				}
				if (this->profile.lua_long_string && c == '[')
				{
					size_t j = this->i + 1;
					while (j < this->src.size() && this->src[j] == '=') ++j;
					if (j < this->src.size() && this->src[j] == '[')
					{
						this->scan_lua_long_bracket(false);
						continue;
					}
				}

				//prefixed identifiers/keywords (@interface, $var, #include, ...)
				if (this->scan_prefixed_token()) continue;

				//identifier / keyword
				if (this->ident_start(c))
				{
					this->scan_ident_or_keyword();
					continue;
				}
				//number
				if (isdigit((unsigned char)c) || (c == '.' && isdigit((unsigned char)this->at(this->i + 1))))
				{
					this->scan_number();
					continue;
				}
				//operators
				if (this->try_operator()) continue;

				//punctuation
				{
					std::string puncts = "(){}[];,.:?@$#";
					if (puncts.find(c) != std::string::npos)
					{
						size_t start = this->i;
						int sl = this->line;
						int sc = this->col;
						this->advance_one();
						if (this->profile.family == "indent")
						{
							if (c == '(' || c == '[' || c == '{') ++this->bracket_depth;
							else if (c == ')' || c == ']' || c == '}') { if (this->bracket_depth > 0) --this->bracket_depth; }
						}
						this->push((int)CtreeTokenKind::punct, start, sl, sc);
						continue;
					}
				}
				//unknown byte: emit error token so no source is ever lost
				{
					size_t start = this->i;
					int sl = this->line;
					int sc = this->col;
					this->advance_one();
					this->push((int)CtreeTokenKind::error, start, sl, sc);
					this->diag("warning", "unexpected-character", std::string("unexpected character: ") + c, sl, sc, start, 1);
				}
			}
			if (this->profile.family == "indent")
			{
				while (this->indent_stack.size() > 1)
				{
					this->indent_stack.pop_back();
					this->push((int)CtreeTokenKind::dedent, this->i, this->line, this->col);
				}
			}
			{
				CtreeToken eof;
				eof.kind = (int)CtreeTokenKind::eof;
				eof.line = this->line;
				eof.col = this->col;
				eof.end_line = this->line;
				eof.end_col = this->col;
				eof.offset = this->src.size();
				eof.length = 0;
				if (!(this->max_tokens > 0 && (int)this->tokens.size() >= this->max_tokens)) this->tokens.push_back(eof);
				else this->overflow = true;
			}
			if (this->overflow) this->diag("warning", "token-limit", "token limit reached; source tree is incomplete", this->line, this->col, this->i, 0);
			return 0;
		}
	};

	int ctree_code_tokenize(const std::string &source, const CtreeCodeProfile &profile,
		std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics, int max_tokens)
	{
		CtreeCodeLexerImpl lexer(source, profile, tokens, diagnostics, max_tokens);
		return lexer.run();
	}

}

using namespace n_tree;

#ifndef TREE_CODE_LEXER_TEST
#define TREE_CODE_LEXER_TEST 0//1
#endif

#if TREE_CODE_LEXER_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
