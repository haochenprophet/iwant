#include "object_expr.h"
#include "object/object.h"
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace n_object {

std::string Cexpr_value::typeName() const
{
	switch (this->type)
	{
	case cexpr_int: return "int";
	case cexpr_uint: return "uint";
	case cexpr_real: return "real";
	case cexpr_bool: return "bool";
	case cexpr_string: return "string";
	case cexpr_bytes: return "bytes";
	case cexpr_handle: return "handle";
	default: return "none";
	}
}

} // namespace n_object

namespace {

class Cexpr_parser_impl
{
public:
	Cexpr_parser_impl(const std::string &text) :text(text), pos(0) {}

	bool parse(Cexpr_node &out)
	{
		if (!this->skip()) return false;
		if (!this->parse_call(out)) return false;
		if (!this->skip()) return false;
		if (this->pos != this->text.size())
			return this->fail("trailing characters");
		return true;
	}

	const std::string &error() const { return this->err; }

private:
	const std::string &text;
	size_t pos;
	std::string err;

	bool fail(const char *message)
	{
		if (this->err.empty())
		{
			this->err = std::string(message) + " at offset " + std::to_string(this->pos);
		}
		return false;
	}

	bool skip()
	{
		while (this->pos < this->text.size())
		{
			char c = this->text[this->pos];
			if (std::isspace(static_cast<unsigned char>(c)))
			{
				++this->pos;
				continue;
			}
			if (c == '/' && this->pos + 1 < this->text.size() && this->text[this->pos + 1] == '/')
			{
				this->pos += 2;
				while (this->pos < this->text.size() && this->text[this->pos] != '\n') ++this->pos;
				continue;
			}
			if (c == '/' && this->pos + 1 < this->text.size() && this->text[this->pos + 1] == '*')
			{
				this->pos += 2;
				size_t end = this->text.find("*/", this->pos);
				if (end == std::string::npos)
				{
					this->pos = this->text.size();
					return this->fail("unterminated block comment");
				}
				this->pos = end + 2;
				continue;
			}
			break;
		}
		return true;
	}

	bool parse_identifier(std::string &name)
	{
		if (this->pos >= this->text.size()) return false;
		unsigned char c = static_cast<unsigned char>(this->text[this->pos]);
		if (!(std::isalpha(c) || c == '_')) return false;
		size_t start = this->pos++;
		while (this->pos < this->text.size())
		{
			unsigned char n = static_cast<unsigned char>(this->text[this->pos]);
			if (!(std::isalnum(n) || n == '_')) break;
			++this->pos;
		}
		name = this->text.substr(start, this->pos - start);
		return true;
	}

	bool parse_string(Cexpr_value &value)
	{
		char quote = this->text[this->pos++];
		std::string out;
		while (this->pos < this->text.size())
		{
			char c = this->text[this->pos++];
			if (c == quote)
			{
				value = Cexpr_value::makeString(out);
				return true;
			}
			if (c != '\\')
			{
				out.push_back(c);
				continue;
			}
			if (this->pos >= this->text.size()) return this->fail("unterminated escape");
			char e = this->text[this->pos++];
			switch (e)
			{
			case 'n': out.push_back('\n'); break;
			case 't': out.push_back('\t'); break;
			case 'r': out.push_back('\r'); break;
			case 'b': out.push_back('\b'); break;
			case 'f': out.push_back('\f'); break;
			case 'v': out.push_back('\v'); break;
			case 'a': out.push_back('\a'); break;
			case '\\': out.push_back('\\'); break;
			case '\'': out.push_back('\''); break;
			case '"': out.push_back('"'); break;
			case '?': out.push_back('?'); break;
			case 'x':
			{
				int value_hex = 0;
				int digits = 0;
				while (digits < 2 && this->pos < this->text.size() &&
					std::isxdigit(static_cast<unsigned char>(this->text[this->pos])))
				{
					char h = this->text[this->pos++];
					value_hex = value_hex * 16 + (h >= '0' && h <= '9' ? h - '0' :
						(h >= 'a' && h <= 'f' ? h - 'a' + 10 : h - 'A' + 10));
					++digits;
				}
				if (digits == 0) return this->fail("invalid \\x escape");
				out.push_back(static_cast<char>(value_hex));
				break;
			}
			default:
				// Keep unknown escapes literal, matching common permissive usage.
				out.push_back(e);
				break;
			}
		}
		return this->fail("unterminated string");
	}

	bool parse_number(Cexpr_value &value)
	{
		const char *start = this->text.c_str() + this->pos;
		char *end = nullptr;
		errno = 0;
		long double real = std::strtod(start, &end);
		if (end == start) return this->fail("invalid number");
		size_t used = static_cast<size_t>(end - start);
		std::string token = this->text.substr(this->pos, used);
		bool is_hex = token.size() > 1 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X');
		bool integer = token.find('.') == std::string::npos &&
			(is_hex ? token.find_first_of("pP") == std::string::npos
				: token.find_first_of("eE") == std::string::npos);
		if (integer)
		{
			char *int_end = nullptr;
			errno = 0;
			long long n = std::strtoll(token.c_str(), &int_end, 0);
			if (int_end != token.c_str() && *int_end == '\0' && errno != ERANGE)
			{
				value = Cexpr_value::makeInt(n);
				this->pos += used;
				return true;
			}
		}
		value = Cexpr_value::makeReal(real);
		this->pos += used;
		return true;
	}

	bool parse_position(Cexpr_node &node)
	{
		++this->pos; // '$'
		bool brace = this->pos < this->text.size() && this->text[this->pos] == '{';
		if (brace) ++this->pos;
		size_t start = this->pos;
		while (this->pos < this->text.size() &&
			std::isdigit(static_cast<unsigned char>(this->text[this->pos]))) ++this->pos;
		if (start == this->pos) return this->fail("invalid positional parameter");
		int n = std::atoi(this->text.substr(start, this->pos - start).c_str());
		if (brace)
		{
			if (this->pos >= this->text.size() || this->text[this->pos] != '}')
				return this->fail("missing '}' in positional parameter");
			++this->pos;
		}
		if (n < 1) return this->fail("positional parameter is 1-based");
		node = Cexpr_node::makePosition(n);
		return true;
	}

	bool parse_call_tail(const std::string &name, Cexpr_node &node)
	{
		if (this->pos >= this->text.size() || this->text[this->pos] != '(')
			return this->fail("expected '('");
		++this->pos;
		node = Cexpr_node::makeCall(name);
		if (!this->skip()) return false;
		if (this->pos < this->text.size() && this->text[this->pos] == ')')
		{
			++this->pos;
			return true;
		}
		while (true)
		{
			Cexpr_node arg;
			if (!this->parse_primary(arg)) return false;
			node.args.push_back(arg);
			if (!this->skip()) return false;
			if (this->pos >= this->text.size()) return this->fail("unterminated call");
			char c = this->text[this->pos];
			if (c == ',') { ++this->pos; continue; }
			if (c == ')') { ++this->pos; return true; }
			return this->fail("expected ',' or ')'");
		}
	}

	bool parse_call(Cexpr_node &node)
	{
		std::string name;
		if (!this->parse_identifier(name)) return this->fail("expected alias");
		if (!this->skip()) return false;
		return this->parse_call_tail(name, node);
	}

	bool parse_primary(Cexpr_node &node)
	{
		if (!this->skip()) return false;
		if (this->pos >= this->text.size()) return this->fail("expected argument");
		char c = this->text[this->pos];

		if (c == '"' || c == '\'')
		{
			Cexpr_value value;
			if (!this->parse_string(value)) return false;
			node = Cexpr_node(); node.value = value; return true;
		}
		if (c == '$')
		{
			return this->parse_position(node);
		}
		if (c == '(')
		{
			++this->pos;
			if (!this->parse_primary(node)) return false;
			if (!this->skip()) return false;
			if (this->pos >= this->text.size() || this->text[this->pos] != ')')
				return this->fail("expected ')'");
			++this->pos;
			return true;
		}
		if (std::isdigit(static_cast<unsigned char>(c)) || c == '+' || c == '-' || c == '.')
		{
			Cexpr_value value;
			if (!this->parse_number(value)) return false;
			node = Cexpr_node(); node.value = value; return true;
		}
		if (std::isalpha(static_cast<unsigned char>(c)) || c == '_')
		{
			std::string name;
			if (!this->parse_identifier(name)) return false;
			if (!this->skip()) return false;
			if (this->pos < this->text.size() && this->text[this->pos] == '(')
				return this->parse_call_tail(name, node);
			if (name == "true") { node = Cexpr_node(); node.value = Cexpr_value::makeBool(true); return true; }
			if (name == "false") { node = Cexpr_node(); node.value = Cexpr_value::makeBool(false); return true; }
			if (name == "null") { node = Cexpr_node(); node.value = Cexpr_value(); return true; }
			return this->fail("bare identifier is not a value");
		}
		return this->fail("unexpected character");
	}
};

}

int Cexpr_parser::parse(const std::string &text, Cexpr_node &out, std::string *error)
{
	Cexpr_parser_impl parser(text);
	if (!parser.parse(out))
	{
		if (error != nullptr) *error = parser.error();
		return -1;
	}
	if (error != nullptr) error->clear();
	return 0;
}

namespace n_object {

static int eval_node(Object *self, const Cexpr_node &node,
	const std::vector<Cexpr_value> &positional, Cexpr_result &result)
{
	if (node.kind == cexpr_literal)
	{
		result.value = node.value;
		result.status = 0;
		return 0;
	}
	if (node.kind == cexpr_position)
	{
		if (node.position < 1 || (size_t)node.position > positional.size())
		{
			result.status = -1;
			result.err = EINVAL;
			return -1;
		}
		result.value = positional[(size_t)node.position - 1];
		result.status = 0;
		return 0;
	}

	std::vector<Cexpr_value> args;
	for (size_t i = 0; i < node.args.size(); ++i)
	{
		Cexpr_result arg_result;
		if (eval_node(self, node.args[i], positional, arg_result) != 0)
		{
			result = arg_result;
			return -1;
		}
		args.push_back(arg_result.value);
	}

	Object *target = nullptr;
	if (self != nullptr && self->can_call_expression(node.alias, args))
	{
		target = self;
	}
	else
	{
		// First pass: exact alias match. Second pass: a package dispatcher
		// such as Clibc that advertises any alias it owns.
		for (size_t pass = 0; pass < 2 && target == nullptr; ++pass)
		{
			if (self == nullptr) break;
			for (std::list<void *>::const_iterator it = self->family.begin();
				it != self->family.end(); ++it)
			{
				Object *o = static_cast<Object *>(*it);
				if (o == nullptr || o == self) continue;
				if (pass == 0 && o->alias != node.alias) continue;
				if (o->can_call_expression(node.alias, args))
				{
					target = o;
					break;
				}
			}
		}
	}

	if (target == nullptr)
	{
		result.status = -2;
		result.err = ENOENT;
		return -2;
	}
	return target->invoke_call_expression(node.alias, args, result);
}

} // namespace n_object

int Object::parse_call_expression(const std::string &text, Cexpr_node &out, std::string *error) const
{
	return Cexpr_parser::parse(text, out, error);
}

int Object::eval_call_expression(const std::string &text, Cexpr_result &result,
	const std::vector<Cexpr_value> &positional)
{
	result = Cexpr_result();
	std::string error;
	Cexpr_node node;
	if (this->parse_call_expression(text, node, &error) != 0)
	{
		result.status = -1;
		result.err = EINVAL;
		return -1;
	}
	return n_object::eval_node(this, node, positional, result);
}

bool Object::can_call_expression(const std::string &alias,
	const std::vector<Cexpr_value> &args) const
{
	(void)alias;
	(void)args;
	return false;
}

int Object::invoke_call_expression(const std::string &alias,
	const std::vector<Cexpr_value> &args, Cexpr_result &result)
{
	(void)alias;
	(void)args;
	result.status = -2;
	result.err = ENOSYS;
	return -2;
}
