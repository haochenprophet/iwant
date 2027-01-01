#include "libc_interp.h"

#include "libc_format.h"
#include "libc_scan.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace n_libc {

namespace {

struct RawStatement
{
	std::string text;
	size_t offset;
	size_t line;
	size_t column;
};

static bool is_ident_start(char c)
{
	return std::isalpha((unsigned char)c) || c == '_';
}

static bool is_ident_char(char c)
{
	return std::isalnum((unsigned char)c) || c == '_';
}

static void compute_line_starts(const std::string &text, std::vector<size_t> &starts)
{
	starts.clear();
	starts.push_back(0);
	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\n') starts.push_back(i + 1);
	}
}

static void position_of(const std::vector<size_t> &starts, size_t offset, size_t &line, size_t &column)
{
	std::vector<size_t>::const_iterator it = std::upper_bound(starts.begin(), starts.end(), offset);

	line = (size_t)(it - starts.begin());
	if (line == 0) line = 1;
	column = offset - starts[line - 1] + 1;
}

static bool reserved_name(const std::string &name)
{
	return name == "let" || name == "print" || name == "true" || name == "false" || name == "null";
}

static void trim_statement(const std::string &script, size_t start, size_t end, std::vector<RawStatement> &out,
	const std::vector<size_t> &starts)
{
	while (start < end && std::isspace((unsigned char)script[start])) ++start;
	while (end > start && std::isspace((unsigned char)script[end - 1])) --end;
	if (start >= end) return;
	RawStatement st;

	st.text = script.substr(start, end - start);
	st.offset = start;
	position_of(starts, start, st.line, st.column);
	out.push_back(st);
}

/* Splits a script into statements on ';' or newline outside strings/comments/
   parentheses.  Newlines inside parentheses or block comments do not split. */
static void split_statements(const std::string &script, std::vector<RawStatement> &out)
{
	std::vector<size_t> starts;
	size_t start = 0;
	int paren_depth = 0;
	bool in_str = false;
	char quote = 0;
	bool in_block = false;
	bool in_line = false;

	compute_line_starts(script, starts);
	for (size_t i = 0; i < script.size(); ++i)
	{
		char c = script[i];

		if (in_line)
		{
			if (c == '\n')
			{
				in_line = false;
				if (paren_depth == 0)
				{
					trim_statement(script, start, i, out, starts);
					start = i + 1;
				}
			}
			continue;
		}
		if (in_block)
		{
			if (c == '*' && i + 1 < script.size() && script[i + 1] == '/')
			{
				in_block = false;
				++i;
			}
			continue;
		}
		if (in_str)
		{
			if (c == '\\') { ++i; continue; }
			if (c == quote) in_str = false;
			continue;
		}
		if (c == '/' && i + 1 < script.size() && script[i + 1] == '/')
		{
			in_line = true;
			++i;
			continue;
		}
		if (c == '/' && i + 1 < script.size() && script[i + 1] == '*')
		{
			in_block = true;
			++i;
			continue;
		}
		if (c == '"' || c == '\'')
		{
			in_str = true;
			quote = c;
			continue;
		}
		if (c == '(') { ++paren_depth; continue; }
		if (c == ')') { if (paren_depth > 0) --paren_depth; continue; }
		if ((c == ';' || c == '\n') && paren_depth == 0)
		{
			trim_statement(script, start, i, out, starts);
			start = i + 1;
		}
	}
	trim_statement(script, start, script.size(), out, starts);
}

/* ---------------- Lexer ---------------- */

struct Token
{
	enum Type { Eof, Ident, Int, Uint, Real, String, Op };
	Type type;
	std::string text;
	LibcValue value;
	size_t pos;

	Token() :type(Eof), pos(0) {}
};

struct Lexer
{
	const std::string &src;
	size_t pos;
	std::string error;
	size_t err_pos;
	std::vector<Token> tokens;

	explicit Lexer(const std::string &s) :src(s), pos(0), err_pos(0) {}

	bool lex();
private:
	bool fail(const std::string &msg, size_t at) { this->error = msg; this->err_pos = at; return false; }
	bool read_string(char quote, Token &tok);
	bool read_number(Token &tok);
};

static bool decode_char_escape(const std::string &src, size_t &pos, char &out)
{
	if (pos >= src.size()) return false;
	char c = src[pos++];

	switch (c)
	{
	case 'n': out = '\n'; return true;
	case 't': out = '\t'; return true;
	case 'r': out = '\r'; return true;
	case 'b': out = '\b'; return true;
	case 'f': out = '\f'; return true;
	case 'v': out = '\v'; return true;
	case 'a': out = '\a'; return true;
	case '\\': out = '\\'; return true;
	case '"': out = '"'; return true;
	case '\'': out = '\''; return true;
	case '?': out = '?'; return true;
	case 'x':
	{
		unsigned int v = 0;
		int n = 0;

		while (pos < src.size() && std::isxdigit((unsigned char)src[pos]) && n < 2)
		{
			char h = src[pos++];
			unsigned int d = (unsigned int)(h >= '0' && h <= '9' ? h - '0' : (h >= 'a' && h <= 'f' ? h - 'a' + 10 : h - 'A' + 10));

			v = v * 16 + d;
			++n;
		}
		out = (char)v;
		return true;
	}
	default:
		if (c >= '0' && c <= '7')
		{
			unsigned int v = (unsigned int)(c - '0');
			int n = 1;

			while (pos < src.size() && src[pos] >= '0' && src[pos] <= '7' && n < 3)
			{
				v = v * 8 + (unsigned int)(src[pos++] - '0');
				++n;
			}
			out = (char)v;
			return true;
		}
		out = c;
		return true;
	}
}

bool Lexer::read_string(char quote, Token &tok)
{
	std::string out;

	++this->pos;//opening quote
	while (this->pos < this->src.size())
	{
		char c = this->src[this->pos];

		if (c == quote)
		{
			++this->pos;
			tok.type = (quote == '"') ? Token::String : Token::Int;
			if (quote == '"') tok.value = LibcValue::makeString(out);
			else if (out.empty()) return this->fail("empty character literal", this->pos);
			else if (out.size() == 1) tok.value = LibcValue::makeInt((unsigned char)out[0]);
			else return this->fail("multi-character character literal", this->pos);
			return true;
		}
		if (c == '\n') return this->fail("unterminated literal", this->pos);
		if (c == '\\')
		{
			++this->pos;
			char d = 0;

			if (!decode_char_escape(this->src, this->pos, d)) return this->fail("bad escape sequence", this->pos);
			out.push_back(d);
			continue;
		}
		if (c == '\n' && quote == '\'') return this->fail("unterminated character literal", this->pos);
		out.push_back(c);
		++this->pos;
	}
	return this->fail("unterminated literal", this->pos);
}

bool Lexer::read_number(Token &tok)
{
	size_t start = this->pos;
	size_t p = start;
	bool base16 = false;
	bool is_real = false;

	if (this->src[p] == '0' && p + 1 < this->src.size() && (this->src[p + 1] == 'x' || this->src[p + 1] == 'X'))
	{
		base16 = true;
		p += 2;
		while (p < this->src.size() && std::isxdigit((unsigned char)this->src[p])) ++p;
	}
	else
	{
		while (p < this->src.size() && std::isdigit((unsigned char)this->src[p])) ++p;
		if (p < this->src.size() && this->src[p] == '.')
		{
			is_real = true;
			++p;
			while (p < this->src.size() && std::isdigit((unsigned char)this->src[p])) ++p;
		}
		if (p < this->src.size() && (this->src[p] == 'e' || this->src[p] == 'E'))
		{
			size_t q = p + 1;

			if (q < this->src.size() && (this->src[q] == '+' || this->src[q] == '-')) ++q;
			if (q < this->src.size() && std::isdigit((unsigned char)this->src[q]))
			{
				is_real = true;
				p = q + 1;
				while (p < this->src.size() && std::isdigit((unsigned char)this->src[p])) ++p;
			}
		}
	}
	if (p == start || (base16 && p == start + 2)) return this->fail("bad number", start);
	bool is_uint = false;
	size_t end = p;

	if (!is_real && p < this->src.size() && (this->src[p] == 'u' || this->src[p] == 'U'))
	{
		is_uint = true;
		++p;
	}
	if (p < this->src.size() && is_ident_char(this->src[p])) return this->fail("bad numeric suffix", p);
	std::string digits = this->src.substr(start, end - start);

	if (is_real)
	{
		char *ep = nullptr;
		long double v;

		errno = 0;
		v = std::strtold(digits.c_str(), &ep);
		if (ep == nullptr || *ep != '\0') return this->fail("bad floating literal", start);
		tok.type = Token::Real;
		tok.value = LibcValue::makeReal(v);
	}
	else
	{
		char *ep = nullptr;
		unsigned long long u;

		errno = 0;
		u = std::strtoull(digits.c_str(), &ep, 0);
		if (ep == nullptr || *ep != '\0') return this->fail("bad integer literal", start);
		if (errno == ERANGE) return this->fail("integer literal out of range", start);
		if (is_uint)
		{
			tok.type = Token::Uint;
			tok.value = LibcValue::makeUInt(u);
		}
		else if (u <= (unsigned long long)LLONG_MAX)
		{
			tok.type = Token::Int;
			tok.value = LibcValue::makeInt((long long)u);
		}
		else if (base16 || (digits.size() > 1 && digits[0] == '0'))
		{
			tok.type = Token::Uint;
			tok.value = LibcValue::makeUInt(u);
		}
		else return this->fail("integer literal out of range", start);
	}
	tok.text = this->src.substr(start, p - start);
	this->pos = p;
	return true;
}

bool Lexer::lex()
{
	this->tokens.clear();
	this->error.clear();
	while (this->pos < this->src.size())
	{
		char c = this->src[this->pos];

		if (std::isspace((unsigned char)c)) { ++this->pos; continue; }
		if (c == '/' && this->pos + 1 < this->src.size() && this->src[this->pos + 1] == '/')
		{
			while (this->pos < this->src.size() && this->src[this->pos] != '\n') ++this->pos;
			continue;
		}
		if (c == '/' && this->pos + 1 < this->src.size() && this->src[this->pos + 1] == '*')
		{
			size_t p = this->pos + 2;

			while (p + 1 < this->src.size() && !(this->src[p] == '*' && this->src[p + 1] == '/')) ++p;
			if (p + 1 >= this->src.size()) return this->fail("unterminated block comment", this->pos);
			this->pos = p + 2;
			continue;
		}
		Token tok;

		tok.pos = this->pos;
		if (is_ident_start(c))
		{
			size_t p = this->pos + 1;

			while (p < this->src.size() && is_ident_char(this->src[p])) ++p;
			tok.type = Token::Ident;
			tok.text = this->src.substr(this->pos, p - this->pos);
			this->pos = p;
			this->tokens.push_back(tok);
			continue;
		}
		if (std::isdigit((unsigned char)c) || (c == '.' && this->pos + 1 < this->src.size() && std::isdigit((unsigned char)this->src[this->pos + 1])))
		{
			if (c == '.')
			{
				/* Leading-dot float. */
				size_t p = this->pos + 1;

				while (p < this->src.size() && std::isdigit((unsigned char)this->src[p])) ++p;
				std::string digits = this->src.substr(this->pos, p - this->pos);
				char *ep = nullptr;
				long double v = std::strtold(digits.c_str(), &ep);

				if (ep == nullptr || *ep != '\0') return this->fail("bad floating literal", this->pos);
				tok.type = Token::Real;
				tok.value = LibcValue::makeReal(v);
				tok.text = digits;
				this->pos = p;
				this->tokens.push_back(tok);
				continue;
			}
			if (!this->read_number(tok)) return false;
			this->tokens.push_back(tok);
			continue;
		}
		if (c == '"' || c == '\'')
		{
			if (!this->read_string(c, tok)) return false;
			tok.text = this->src.substr(tok.pos, this->pos - tok.pos);
			this->tokens.push_back(tok);
			continue;
		}
		static const char *two_ops[] = { "==", "!=", "<=", ">=", "&&", "||" };
		bool matched = false;

		if (this->pos + 1 < this->src.size())
		{
			std::string pair = this->src.substr(this->pos, 2);

			for (size_t k = 0; k < sizeof(two_ops) / sizeof(two_ops[0]); ++k)
			{
				if (pair == two_ops[k])
				{
					tok.type = Token::Op;
					tok.text = pair;
					this->pos += 2;
					this->tokens.push_back(tok);
					matched = true;
					break;
				}
			}
		}
		if (matched) continue;
		if (std::strchr("+-*/%!<>=(),;", c) == nullptr) return this->fail(std::string("unexpected character '") + c + "'", this->pos);
		tok.type = Token::Op;
		tok.text = std::string(1, c);
		++this->pos;
		this->tokens.push_back(tok);
	}
	Token eof;

	eof.type = Token::Eof;
	eof.pos = this->src.size();
	this->tokens.push_back(eof);
	return true;
}

/* ---------------- Parser ---------------- */

struct Node
{
	enum Kind { Lit, Var, Call, Unary, Binary };
	Kind kind;
	LibcValue lit;
	std::string name;
	std::vector<Node> kids;
	size_t pos;

	Node() :kind(Lit), pos(0) {}
};

struct ParsedStatement
{
	enum Kind { Let, Assign, Print, Expr };
	Kind kind;
	std::string name;
	Node expr;
	size_t pos;

	ParsedStatement() :kind(Expr), pos(0) {}
};

struct Parser
{
	const std::vector<Token> &tokens;
	size_t pos;
	std::string error;
	size_t err_pos;

	explicit Parser(const std::vector<Token> &t) :tokens(t), pos(0), err_pos(0) {}

	const Token &peek(size_t ahead = 0) const
	{
		size_t i = this->pos + ahead;

		if (i >= this->tokens.size()) i = this->tokens.size() - 1;
		return this->tokens[i];
	}
	bool fail(const std::string &msg)
	{
		if (this->error.empty()) { this->error = msg; this->err_pos = this->peek().pos; }
		return false;
	}
	bool is_op(const char *op, size_t ahead = 0) const
	{
		const Token &t = this->peek(ahead);

		return t.type == Token::Op && t.text == op;
	}
	bool accept_op(const char *op)
	{
		if (!this->is_op(op)) return false;
		++this->pos;
		return true;
	}
	bool expect_op(const char *op)
	{
		if (this->accept_op(op)) return true;
		return this->fail(std::string("expected '") + op + "'");
	}
	bool parse_expr(Node &out) { return this->parse_or(out); }
	bool parse_or(Node &out);
	bool parse_and(Node &out);
	bool parse_cmp(Node &out);
	bool parse_add(Node &out);
	bool parse_mul(Node &out);
	bool parse_unary(Node &out);
	bool parse_primary(Node &out);
	bool parse_statement(ParsedStatement &out);
};

static Node make_binary(const std::string &op, const Node &a, const Node &b, size_t pos)
{
	Node n;

	n.kind = Node::Binary;
	n.name = op;
	n.pos = pos;
	n.kids.push_back(a);
	n.kids.push_back(b);
	return n;
}

bool Parser::parse_or(Node &out)
{
	Node left;

	if (!this->parse_and(left)) return false;
	while (this->is_op("||"))
	{
		size_t p = this->peek().pos;

		++this->pos;
		Node right;

		if (!this->parse_and(right)) return false;
		left = make_binary("||", left, right, p);
	}
	out = left;
	return true;
}

bool Parser::parse_and(Node &out)
{
	Node left;

	if (!this->parse_cmp(left)) return false;
	while (this->is_op("&&"))
	{
		size_t p = this->peek().pos;

		++this->pos;
		Node right;

		if (!this->parse_cmp(right)) return false;
		left = make_binary("&&", left, right, p);
	}
	out = left;
	return true;
}

bool Parser::parse_cmp(Node &out)
{
	Node left;

	if (!this->parse_add(left)) return false;
	while (this->is_op("==") || this->is_op("!=") || this->is_op("<") || this->is_op("<=") ||
		this->is_op(">") || this->is_op(">="))
	{
		size_t p = this->peek().pos;
		std::string op = this->peek().text;
		Node right;

		++this->pos;
		if (!this->parse_add(right)) return false;
		left = make_binary(op, left, right, p);
	}
	out = left;
	return true;
}

bool Parser::parse_add(Node &out)
{
	Node left;

	if (!this->parse_mul(left)) return false;
	while (this->is_op("+") || this->is_op("-"))
	{
		size_t p = this->peek().pos;
		std::string op = this->peek().text;
		Node right;

		++this->pos;
		if (!this->parse_mul(right)) return false;
		left = make_binary(op, left, right, p);
	}
	out = left;
	return true;
}

bool Parser::parse_mul(Node &out)
{
	Node left;

	if (!this->parse_unary(left)) return false;
	while (this->is_op("*") || this->is_op("/") || this->is_op("%"))
	{
		size_t p = this->peek().pos;
		std::string op = this->peek().text;
		Node right;

		++this->pos;
		if (!this->parse_unary(right)) return false;
		left = make_binary(op, left, right, p);
	}
	out = left;
	return true;
}

bool Parser::parse_unary(Node &out)
{
	if (this->is_op("!") || this->is_op("-") || this->is_op("+"))
	{
		Node n;
		size_t p = this->peek().pos;
		std::string op = this->peek().text;

		n.kind = Node::Unary;
		n.name = op;
		n.pos = p;
		++this->pos;
		Node inner;

		if (!this->parse_unary(inner)) return false;
		n.kids.push_back(inner);
		out = n;
		return true;
	}
	return this->parse_primary(out);
}

bool Parser::parse_primary(Node &out)
{
	const Token &t = this->peek();

	if (t.type == Token::Int || t.type == Token::Uint || t.type == Token::Real || t.type == Token::String)
	{
		Node n;

		n.kind = Node::Lit;
		n.lit = t.value;
		n.pos = t.pos;
		++this->pos;
		out = n;
		return true;
	}
	if (t.type == Token::Ident)
	{
		if (t.text == "true" || t.text == "false")
		{
			Node n;

			n.kind = Node::Lit;
			n.lit = LibcValue::makeBool(t.text == "true");
			n.pos = t.pos;
			++this->pos;
			out = n;
			return true;
		}
		if (t.text == "null")
		{
			Node n;

			n.kind = Node::Lit;
			n.lit = LibcValue();
			n.pos = t.pos;
			++this->pos;
			out = n;
			return true;
		}
		if (reserved_name(t.text))
		{
			/* `print(...)` is statement syntax; other keywords need a call or are invalid. */
			return this->fail("unexpected keyword '" + t.text + "'");
		}
		Node n;
		size_t p = t.pos;
		std::string name = t.text;

		++this->pos;
		if (this->is_op("("))
		{
			++this->pos;
			n.kind = Node::Call;
			n.name = name;
			n.pos = p;
			if (!this->is_op(")"))
			{
				while (true)
				{
					Node arg;

					if (!this->parse_expr(arg)) return false;
					n.kids.push_back(arg);
					if (this->accept_op(",")) continue;
					break;
				}
			}
			if (!this->expect_op(")")) return false;
		}
		else
		{
			n.kind = Node::Var;
			n.name = name;
			n.pos = p;
		}
		out = n;
		return true;
	}
	if (this->accept_op("("))
	{
		Node n;

		if (!this->parse_expr(n)) return false;
		if (!this->expect_op(")")) return false;
		out = n;
		return true;
	}
	if (t.type == Token::Eof) return this->fail("unexpected end of statement");
	return this->fail("unexpected token '" + t.text + "'");
}

bool Parser::parse_statement(ParsedStatement &out)
{
	const Token &t = this->peek();

	if (t.type == Token::Eof) return this->fail("empty statement");
	if (t.type == Token::Ident && t.text == "let")
	{
		out.kind = ParsedStatement::Let;
		out.pos = t.pos;
		++this->pos;
		if (this->peek().type != Token::Ident) return this->fail("expected variable name after let");
		std::string name = this->peek().text;

		if (reserved_name(name)) return this->fail("reserved name '" + name + "'");
		out.name = name;
		++this->pos;
		if (!this->expect_op("=")) return false;
		if (!this->parse_expr(out.expr)) return false;
	}
	else if (t.type == Token::Ident && this->is_op("=", 1))
	{
		if (reserved_name(t.text)) return this->fail("reserved name '" + t.text + "'");
		out.kind = ParsedStatement::Assign;
		out.name = t.text;
		out.pos = t.pos;
		this->pos += 2;
		if (!this->parse_expr(out.expr)) return false;
	}
	else if (t.type == Token::Ident && t.text == "print")
	{
		out.kind = ParsedStatement::Print;
		out.pos = t.pos;
		++this->pos;
		if (!this->parse_expr(out.expr)) return false;
	}
	else
	{
		out.kind = ParsedStatement::Expr;
		out.pos = t.pos;
		if (!this->parse_expr(out.expr)) return false;
	}
	if (this->peek().type != Token::Eof) return this->fail("unexpected token '" + this->peek().text + "'");
	return true;
}

/* ---------------- Runtime ---------------- */

static bool add_ll(long long a, long long b, long long &r)
{
	if ((b > 0 && a > LLONG_MAX - b) || (b < 0 && a < LLONG_MIN - b)) return false;
	r = a + b;
	return true;
}

static bool sub_ll(long long a, long long b, long long &r)
{
	if ((b < 0 && a > LLONG_MAX + b) || (b > 0 && a < LLONG_MIN + b)) return false;
	r = a - b;
	return true;
}

static bool mul_ll(long long a, long long b, long long &r)
{
	if (a == 0 || b == 0) { r = 0; return true; }
	if ((a == -1 && b == LLONG_MIN) || (b == -1 && a == LLONG_MIN)) return false;
	if (a > 0)
	{
		if (b > 0) { if (a > LLONG_MAX / b) return false; }
		else { if (b < LLONG_MIN / a) return false; }
	}
	else
	{
		if (b > 0) { if (a < LLONG_MIN / b) return false; }
		else { if (a < LLONG_MAX / b) return false; }
	}
	r = a * b;
	return true;
}

static std::string hex_of(const unsigned char *p, size_t n)
{
	static const char *digits = "0123456789abcdef";
	std::string out;

	out.reserve(n * 2);
	for (size_t i = 0; i < n; ++i)
	{
		out.push_back(digits[p[i] >> 4]);
		out.push_back(digits[p[i] & 15]);
	}
	return out;
}

static std::string print_text(const LibcValue &v)
{
	switch (v.type)
	{
	case libc_string: return v.s;
	case libc_bytes:
		return hex_of(v.b.empty() ? nullptr : &v.b[0], v.b.size());
	case libc_int: return std::to_string(v.i);
	case libc_uint: return std::to_string(v.u);
	case libc_real:
	{
		std::string s = v.describe();
		return s;
	}
	case libc_bool: return v.i ? "true" : "false";
	case libc_handle: return v.describe();
	case libc_void:
	default: return "void";
	}
}

static bool is_integral_value(const LibcValue &v)
{
	return v.type == libc_int || v.type == libc_uint || v.type == libc_bool;
}

static bool is_numeric_value(const LibcValue &v)
{
	return is_integral_value(v) || v.type == libc_real;
}

static bool truthy(const LibcValue &v)
{
	switch (v.type)
	{
	case libc_void: return false;
	case libc_bool: return v.i != 0;
	case libc_int: return v.i != 0;
	case libc_uint: return v.u != 0;
	case libc_real: return v.r != 0.0L;
	case libc_string: return !v.s.empty();
	case libc_bytes: return !v.b.empty();
	case libc_handle: return v.i != 0;
	default: return false;
	}
}

static long double to_real(const LibcValue &v)
{
	if (v.type == libc_real) return v.r;
	if (v.type == libc_uint) return (long double)v.u;
	if (v.type == libc_int || v.type == libc_bool) return (long double)v.i;
	return 0.0L;
}

static bool to_long(const LibcValue &v, long long &out)
{
	if (v.type == libc_int || v.type == libc_bool) { out = v.i; return true; }
	if (v.type == libc_uint)
	{
		if (v.u > (unsigned long long)LLONG_MAX) return false;
		out = (long long)v.u;
		return true;
	}
	return false;
}

static int cmp_integral(const LibcValue &a, const LibcValue &b)
{
	bool au = a.type == libc_uint;
	bool bu = b.type == libc_uint;

	if (!au && !bu)
	{
		long long x = a.i;
		long long y = b.i;

		return x < y ? -1 : (x > y ? 1 : 0);
	}
	if (au && bu)
	{
		return a.u < b.u ? -1 : (a.u > b.u ? 1 : 0);
	}
	if (au)
	{
		if (b.i < 0) return 1;
		unsigned long long y = (unsigned long long)b.i;

		return a.u < y ? -1 : (a.u > y ? 1 : 0);
	}
	if (a.i < 0) return -1;
	{
		unsigned long long x = (unsigned long long)a.i;

		return x < b.u ? -1 : (x > b.u ? 1 : 0);
	}
}

static unsigned char *libc_mem_lookup(ClibcRegistry &reg, const LibcValue &v, size_t *sz)
{
	if (v.type != libc_handle) return nullptr;
	return (unsigned char *)reg.handles().lookup(v.i, libc_handle_memory, sz);
}

struct Runtime
{
	ClibcRegistry &reg;
	const ClibcInterpOptions &opt;
	ClibcInterpResult &res;
	const std::string &script;
	std::vector<size_t> line_starts;
	int depth;

	Runtime(ClibcRegistry &r, const ClibcInterpOptions &o, ClibcInterpResult &rr, const std::string &s)
		:reg(r), opt(o), res(rr), script(s), depth(0)
	{
		compute_line_starts(this->script, this->line_starts);
	}

	bool fail(size_t abs_off, const std::string &msg, int err = 0)
	{
		if (!this->res.error.empty()) return false;
		this->res.status = -1;
		this->res.err = err;
		position_of(this->line_starts, abs_off, this->res.line, this->res.column);
		std::ostringstream os;

		os << this->res.line << ":" << this->res.column << ": " << msg;
		this->res.error = os.str();
		return false;
	}

	bool append_output(const std::string &s, size_t abs_off)
	{
		if (this->res.output.size() + s.size() > this->opt.max_output)
			return this->fail(abs_off, "output budget exceeded", EOVERFLOW);
		this->res.output += s;
		return true;
	}

	bool check_value(const LibcValue &v, size_t abs_off)
	{
		if (v.type == libc_string && v.s.size() > this->opt.max_value_bytes)
			return this->fail(abs_off, "string value exceeds budget", EOVERFLOW);
		if (v.type == libc_bytes && v.b.size() > this->opt.max_value_bytes)
			return this->fail(abs_off, "bytes value exceeds budget", EOVERFLOW);
		return true;
	}

	bool assign_var(const std::string &name, const LibcValue &v, size_t abs_off)
	{
		if (!this->check_value(v, abs_off)) return false;
		if (this->res.variables.find(name) == this->res.variables.end() &&
			this->res.variables.size() >= this->opt.max_variables)
			return this->fail(abs_off, "variable budget exceeded", EOVERFLOW);
		this->res.variables[name] = v;
		return true;
	}

	bool builtin(const std::string &name, const std::vector<LibcValue> &args, size_t abs_off,
		LibcValue &out, bool &handled);
	bool eval(const Node &n, size_t abs_off, LibcValue &out);
	bool call(const Node &n, size_t abs_off, LibcValue &out);
	bool eval_binary(const std::string &op, const LibcValue &a, const LibcValue &b,
		size_t abs_off, LibcValue &out);
	bool eval_unary(const std::string &op, const LibcValue &v, size_t abs_off, LibcValue &out);
};

struct DepthGuard
{
	int &depth;
	explicit DepthGuard(int &d) :depth(d) { ++depth; }
	~DepthGuard() { --depth; }
};

bool Runtime::eval(const Node &n, size_t abs_off, LibcValue &out)
{
	DepthGuard guard(this->depth);

	++this->res.steps;
	if (this->res.steps > this->opt.max_steps) return this->fail(abs_off + n.pos, "step budget exceeded", EOVERFLOW);
	if ((size_t)this->depth > this->opt.max_depth) return this->fail(abs_off + n.pos, "recursion depth exceeded", EOVERFLOW);
	size_t here = abs_off + n.pos;

	switch (n.kind)
	{
	case Node::Lit:
		out = n.lit;
		return true;
	case Node::Var:
	{
		std::map<std::string, LibcValue>::const_iterator it = this->res.variables.find(n.name);

		if (it == this->res.variables.end()) return this->fail(here, "undefined variable '" + n.name + "'", ENOENT);
		out = it->second;
		return true;
	}
	case Node::Call:
		return this->call(n, abs_off, out);
	case Node::Unary:
	{
		LibcValue v;

		if (!this->eval(n.kids[0], abs_off, v)) return false;
		return this->eval_unary(n.name, v, here, out);
	}
	case Node::Binary:
	{
		/* Short-circuit logical operators. */
		if (n.name == "&&" || n.name == "||")
		{
			LibcValue left;

			if (!this->eval(n.kids[0], abs_off, left)) return false;
			bool lt = truthy(left);

			if ((n.name == "&&" && !lt) || (n.name == "||" && lt))
			{
				out = LibcValue::makeBool(lt);
				return true;
			}
			LibcValue right;

			if (!this->eval(n.kids[1], abs_off, right)) return false;
			out = LibcValue::makeBool(truthy(right));
			return true;
		}
		LibcValue a;
		LibcValue b;

		if (!this->eval(n.kids[0], abs_off, a)) return false;
		if (!this->eval(n.kids[1], abs_off, b)) return false;
		return this->eval_binary(n.name, a, b, here, out);
	}
	default:
		return this->fail(here, "internal expression error", EINVAL);
	}
}

bool Runtime::eval_unary(const std::string &op, const LibcValue &v, size_t abs_off, LibcValue &out)
{
	if (op == "!")
	{
		out = LibcValue::makeBool(!truthy(v));
		return true;
	}
	if (op == "+")
	{
		if (!is_numeric_value(v)) return this->fail(abs_off, "unary + needs a number", EINVAL);
		out = v;
		return true;
	}
	if (op == "-")
	{
		if (v.type == libc_real) { out = LibcValue::makeReal(-v.r); return true; }
		if (v.type == libc_uint)
		{
			if (v.u > (unsigned long long)LLONG_MAX) return this->fail(abs_off, "negation overflow", ERANGE);
			out = LibcValue::makeInt(-(long long)v.u);
			return true;
		}
		if (v.type == libc_int || v.type == libc_bool)
		{
			if (v.i == LLONG_MIN) return this->fail(abs_off, "negation overflow", ERANGE);
			out = LibcValue::makeInt(-v.i);
			return true;
		}
		return this->fail(abs_off, "unary - needs a number", EINVAL);
	}
	return this->fail(abs_off, "unknown unary operator", EINVAL);
}

bool Runtime::eval_binary(const std::string &op, const LibcValue &a, const LibcValue &b,
	size_t abs_off, LibcValue &out)
{
	if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%")
	{
		if (op == "+" && a.type == libc_string && b.type == libc_string)
		{
			if (a.s.size() + b.s.size() > this->opt.max_value_bytes)
				return this->fail(abs_off, "string concatenation exceeds budget", EOVERFLOW);
			out = LibcValue::makeString(a.s + b.s);
			return true;
		}
		if (op == "+" && a.type == libc_bytes && b.type == libc_bytes)
		{
			if (a.b.size() + b.b.size() > this->opt.max_value_bytes)
				return this->fail(abs_off, "bytes concatenation exceeds budget", EOVERFLOW);
			std::vector<unsigned char> v(a.b);

			v.insert(v.end(), b.b.begin(), b.b.end());
			out = LibcValue::makeBytes(v);
			return true;
		}
		if (!is_numeric_value(a) || !is_numeric_value(b))
			return this->fail(abs_off, "operator '" + op + "' needs numeric or matching string/bytes operands", EINVAL);
		if (op == "%" && (a.type == libc_real || b.type == libc_real))
			return this->fail(abs_off, "operator '%' needs integer operands", EINVAL);
		if (a.type == libc_real || b.type == libc_real)
		{
			long double x = to_real(a);
			long double y = to_real(b);
			long double r = 0;

			if (op == "+") r = x + y;
			else if (op == "-") r = x - y;
			else if (op == "*") r = x * y;
			else r = x / y;
			out = LibcValue::makeReal(r);
			return true;
		}
		long long x = 0;
		long long y = 0;
		long long r = 0;

		if (!to_long(a, x) || !to_long(b, y)) return this->fail(abs_off, "integer conversion overflow", ERANGE);
		if (op == "+") { if (!add_ll(x, y, r)) return this->fail(abs_off, "integer overflow", ERANGE); }
		else if (op == "-") { if (!sub_ll(x, y, r)) return this->fail(abs_off, "integer overflow", ERANGE); }
		else if (op == "*") { if (!mul_ll(x, y, r)) return this->fail(abs_off, "integer overflow", ERANGE); }
		else if (op == "/" || op == "%")
		{
			if (y == 0) return this->fail(abs_off, "division by zero", EINVAL);
			if (x == LLONG_MIN && y == -1)
			{
				if (op == "/") return this->fail(abs_off, "division overflow", ERANGE);
				r = 0;
			}
			else r = (op == "/") ? x / y : x % y;
		}
		out = LibcValue::makeInt(r);
		return true;
	}
	if (op == "==" || op == "!=" || op == "<" || op == "<=" || op == ">" || op == ">=")
	{
		int cmp = 0;

		if (is_numeric_value(a) && is_numeric_value(b))
		{
			if (a.type == libc_real || b.type == libc_real)
			{
				long double x = to_real(a);
				long double y = to_real(b);

				cmp = x < y ? -1 : (x > y ? 1 : 0);
			}
			else cmp = cmp_integral(a, b);
		}
		else if ((a.type == libc_string || a.type == libc_bytes) &&
			(b.type == libc_string || b.type == libc_bytes))
		{
			std::string x = (a.type == libc_string) ? a.s : std::string(a.b.begin(), a.b.end());
			std::string y = (b.type == libc_string) ? b.s : std::string(b.b.begin(), b.b.end());

			cmp = x < y ? -1 : (x > y ? 1 : 0);
		}
		else if (a.type == libc_handle && b.type == libc_handle)
		{
			cmp = a.i < b.i ? -1 : (a.i > b.i ? 1 : 0);
		}
		else if (a.type == libc_void && b.type == libc_void)
		{
			cmp = 0;
		}
		else return this->fail(abs_off, "cannot compare values of different types", EINVAL);
		bool eq = cmp == 0;

		if (op == "==") out = LibcValue::makeBool(eq);
		else if (op == "!=") out = LibcValue::makeBool(!eq);
		else if (op == "<") out = LibcValue::makeBool(cmp < 0);
		else if (op == "<=") out = LibcValue::makeBool(cmp <= 0);
		else if (op == ">") out = LibcValue::makeBool(cmp > 0);
		else out = LibcValue::makeBool(cmp >= 0);
		return true;
	}
	return this->fail(abs_off, "unknown operator '" + op + "'", EINVAL);
}

bool Runtime::builtin(const std::string &name, const std::vector<LibcValue> &args, size_t abs_off,
	LibcValue &out, bool &handled)
{
	handled = true;
	if (name == "bytes")
	{
		if (args.size() != 1 || !is_integral_value(args[0])) return this->fail(abs_off, "bytes(n) needs one integer", EINVAL);
		long long n = 0;

		if (!to_long(args[0], n) || n < 0 || (size_t)n > this->opt.max_value_bytes)
			return this->fail(abs_off, "bytes(n) size out of range", ERANGE);
		out = LibcValue::makeBytes(std::vector<unsigned char>((size_t)n, 0));
		return true;
	}
	if (name == "bytes_hex")
	{
		if (args.size() != 1 || !(args[0].type == libc_string || args[0].type == libc_bytes))
			return this->fail(abs_off, "bytes_hex(s) needs a string", EINVAL);
		std::string s = (args[0].type == libc_string) ? args[0].s : std::string(args[0].b.begin(), args[0].b.end());

		if (s.size() % 2 != 0 || s.size() / 2 > this->opt.max_value_bytes)
			return this->fail(abs_off, "bytes_hex needs even-length hex within budget", ERANGE);
		std::vector<unsigned char> outv;

		outv.reserve(s.size() / 2);
		for (size_t i = 0; i < s.size(); i += 2)
		{
			int hi = std::isxdigit((unsigned char)s[i]) ? (s[i] >= '0' && s[i] <= '9' ? s[i] - '0' : (s[i] >= 'a' && s[i] <= 'f' ? s[i] - 'a' + 10 : s[i] - 'A' + 10)) : -1;
			int lo = std::isxdigit((unsigned char)s[i + 1]) ? (s[i + 1] >= '0' && s[i + 1] <= '9' ? s[i + 1] - '0' : (s[i + 1] >= 'a' && s[i + 1] <= 'f' ? s[i + 1] - 'a' + 10 : s[i + 1] - 'A' + 10)) : -1;

			if (hi < 0 || lo < 0) return this->fail(abs_off, "bytes_hex has a non-hex digit", EINVAL);
			outv.push_back((unsigned char)(hi * 16 + lo));
		}
		out = LibcValue::makeBytes(outv);
		return true;
	}
	if (name == "hex")
	{
		if (args.size() != 1) return this->fail(abs_off, "hex(v) needs one argument", EINVAL);
		if (args[0].type == libc_string)
		{
			out = LibcValue::makeString(hex_of((const unsigned char *)args[0].s.data(), args[0].s.size()));
			return true;
		}
		if (args[0].type == libc_bytes)
		{
			out = LibcValue::makeString(hex_of(args[0].b.empty() ? nullptr : &args[0].b[0], args[0].b.size()));
			return true;
		}
		size_t sz = 0;
		unsigned char *p = libc_mem_lookup(this->reg, args[0], &sz);

		if (p == nullptr) return this->fail(abs_off, "hex(v) needs string, bytes or memory handle", EINVAL);
		if (sz > this->opt.max_value_bytes) return this->fail(abs_off, "hex output exceeds budget", EOVERFLOW);
		out = LibcValue::makeString(hex_of(p, sz));
		return true;
	}
	if (name == "len")
	{
		if (args.size() != 1) return this->fail(abs_off, "len(v) needs one argument", EINVAL);
		if (args[0].type == libc_string) { out = LibcValue::makeUInt(args[0].s.size()); return true; }
		if (args[0].type == libc_bytes) { out = LibcValue::makeUInt(args[0].b.size()); return true; }
		size_t sz = 0;
		unsigned char *p = libc_mem_lookup(this->reg, args[0], &sz);

		if (p == nullptr) return this->fail(abs_off, "len(v) needs string, bytes or memory handle", EINVAL);
		out = LibcValue::makeUInt(sz);
		return true;
	}
	if (name == "type")
	{
		if (args.size() != 1) return this->fail(abs_off, "type(v) needs one argument", EINVAL);
		out = LibcValue::makeString(args[0].typeName());
		return true;
	}
	if (name == "int" || name == "uint" || name == "real" || name == "str" || name == "bool")
	{
		if (args.size() != 1) return this->fail(abs_off, name + "(v) needs one argument", EINVAL);
		const LibcValue &v = args[0];

		if (name == "bool") { out = LibcValue::makeBool(truthy(v)); return true; }
		if (name == "str")
		{
			if (v.type == libc_string) { out = v; return true; }
			if (v.type == libc_bytes) { out = LibcValue::makeString(std::string(v.b.begin(), v.b.end())); return true; }
			out = LibcValue::makeString(print_text(v));
			return true;
		}
		if (name == "real")
		{
			if (v.type == libc_real) { out = v; return true; }
			if (is_integral_value(v)) { out = LibcValue::makeReal(to_real(v)); return true; }
			if (v.type == libc_string)
			{
				char *ep = nullptr;
				long double r = std::strtold(v.s.c_str(), &ep);

				if (ep == nullptr || *ep != '\0') return this->fail(abs_off, "real(): bad string", EINVAL);
				out = LibcValue::makeReal(r);
				return true;
			}
			return this->fail(abs_off, "real(): unsupported value", EINVAL);
		}
		if (name == "int")
		{
			if (v.type == libc_int || v.type == libc_bool) { out = v; return true; }
			if (v.type == libc_uint)
			{
				if (v.u > (unsigned long long)LLONG_MAX) return this->fail(abs_off, "int(): out of range", ERANGE);
				out = LibcValue::makeInt((long long)v.u);
				return true;
			}
			if (v.type == libc_real)
			{
				if (v.r < (long double)LLONG_MIN || v.r > (long double)LLONG_MAX)
					return this->fail(abs_off, "int(): out of range", ERANGE);
				out = LibcValue::makeInt((long long)v.r);
				return true;
			}
			if (v.type == libc_string)
			{
				char *ep = nullptr;
				long long r;

				errno = 0;
				r = std::strtoll(v.s.c_str(), &ep, 0);
				if (ep == v.s.c_str() || *ep != '\0' || errno == ERANGE) return this->fail(abs_off, "int(): bad string", EINVAL);
				out = LibcValue::makeInt(r);
				return true;
			}
			return this->fail(abs_off, "int(): unsupported value", EINVAL);
		}
		if (name == "uint")
		{
			if (v.type == libc_uint) { out = v; return true; }
			if (v.type == libc_bool) { out = LibcValue::makeUInt(v.i != 0 ? 1u : 0u); return true; }
			if (v.type == libc_int)
			{
				if (v.i < 0) return this->fail(abs_off, "uint(): negative value", ERANGE);
				out = LibcValue::makeUInt((unsigned long long)v.i);
				return true;
			}
			if (v.type == libc_real)
			{
				if (v.r < 0 || v.r > (long double)ULLONG_MAX) return this->fail(abs_off, "uint(): out of range", ERANGE);
				out = LibcValue::makeUInt((unsigned long long)v.r);
				return true;
			}
			if (v.type == libc_string)
			{
				char *ep = nullptr;
				unsigned long long r;

				errno = 0;
				r = std::strtoull(v.s.c_str(), &ep, 0);
				if (ep == v.s.c_str() || *ep != '\0' || errno == ERANGE) return this->fail(abs_off, "uint(): bad string", EINVAL);
				out = LibcValue::makeUInt(r);
				return true;
			}
			return this->fail(abs_off, "uint(): unsupported value", EINVAL);
		}
	}
	handled = false;
	return true;
}

bool Runtime::call(const Node &n, size_t abs_off, LibcValue &out)
{
	std::vector<LibcValue> args;

	for (size_t i = 0; i < n.kids.size(); ++i)
	{
		LibcValue v;

		if (!this->eval(n.kids[i], abs_off, v)) return false;
		args.push_back(v);
	}
	size_t here = abs_off + n.pos;
	bool handled = false;

	if (!this->builtin(n.name, args, here, out, handled)) return false;
	if (handled)
	{
		++this->res.steps;
		if (this->res.steps > this->opt.max_steps) return this->fail(here, "step budget exceeded", EOVERFLOW);
		if (this->opt.trace) this->res.trace.push_back("builtin " + n.name);
		return this->check_value(out, here);
	}
	const LibcSignature *sig = this->reg.find(n.name.c_str(), args);

	if (sig == nullptr)
	{
		std::ostringstream os;

		os << "unknown or unbound function '" << n.name << "'";
		if (!this->reg.find_all(n.name.c_str()).empty()) os << " (no matching overload)";
		return this->fail(here, os.str(), ENOENT);
	}
	/* fopen may write depending on its mode; require fs-write for w/a/+ modes. */
	if (n.name == "fopen" && args.size() > 1 && args[1].isStringLike())
	{
		std::string mode = args[1].asString();
		bool write_mode = mode.find('w') != std::string::npos || mode.find('a') != std::string::npos ||
			mode.find('+') != std::string::npos;

		if (write_mode && !this->opt.policy.allows(libc_flag_fs_write))
			return this->fail(here, "policy denies fopen write mode (missing fs-write)", EPERM);
	}
	if (!this->opt.policy.allows(*sig))
	{
		std::vector<std::string> missing = this->opt.policy.denied_flags(sig->flags);
		std::ostringstream os;

		os << "policy denies '" << sig->alias << "' (missing:";
		for (size_t i = 0; i < missing.size(); ++i) os << (i ? "," : " ") << missing[i];
		os << ")";
		return this->fail(here, os.str(), EPERM);
	}
	LibcResult r;
	int rc = this->reg.invoke(n.name.c_str(), args, r);

	if (!r.output.empty())
	{
		if (!this->append_output(r.output, here)) return false;
	}
	if (rc != 0)
	{
		std::ostringstream os;

		os << "call '" << n.name << "' failed (status=" << r.status << ", errno=" << r.err << ")";
		return this->fail(here, os.str(), r.err != 0 ? r.err : EINVAL);
	}
	if (this->opt.trace)
	{
		std::ostringstream os;

		os << "call " << n.name << "(" << args.size() << ") -> " << r.value.describe();
		this->res.trace.push_back(os.str());
	}
	out = r.value;
	return this->check_value(out, here);
}

} // namespace

int ClibcInterpreter::run(const std::string &script, ClibcRegistry &registry,
	ClibcInterpResult &result, const ClibcInterpOptions &options)
{
	std::vector<RawStatement> stmts;
	Runtime rt(registry, options, result, script);

	result = ClibcInterpResult();
	split_statements(script, stmts);
	for (size_t s = 0; s < stmts.size(); ++s)
	{
		const RawStatement &raw = stmts[s];
		Lexer lex(raw.text);

		if (!lex.lex()) return rt.fail(raw.offset + lex.err_pos, lex.error, EINVAL) ? 0 : -1;
		if (lex.tokens.size() == 1 && lex.tokens[0].type == Token::Eof) continue;
		Parser parser(lex.tokens);
		ParsedStatement st;

		if (!parser.parse_statement(st))
		{
			rt.fail(raw.offset + parser.err_pos, parser.error, EINVAL);
			return -1;
		}
		DepthGuard guard(rt.depth);

		++rt.res.steps;
		if (rt.res.steps > options.max_steps)
		{
			rt.fail(raw.offset, "step budget exceeded", EOVERFLOW);
			return -1;
		}
		LibcValue v;

		if (!rt.eval(st.expr, raw.offset, v)) return -1;
		if (st.kind == ParsedStatement::Let || st.kind == ParsedStatement::Assign)
		{
			if (!rt.assign_var(st.name, v, raw.offset + st.pos)) return -1;
		}
		else if (st.kind == ParsedStatement::Print)
		{
			std::string text = print_text(v) + "\n";

			if (!rt.append_output(text, raw.offset + st.pos)) return -1;
			rt.res.print_output += text;
		}
		else
		{
			/* Bare expression: call output was already captured; ignore value. */
		}
		rt.res.value = v;
	}
	result.status = 0;
	result.err = 0;
	return 0;
}

}
