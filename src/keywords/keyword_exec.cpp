#include "keyword_exec.h"
#include "keyword_tree.h"

#include "code/code_lexer.h"
#include "keyword.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace n_keyword {

	static bool is_number_text(const std::string &text)
	{
		if (text.find('.') != std::string::npos) return true;
		if (text.find('e') != std::string::npos || text.find('E') != std::string::npos) return true;
		return false;
	}

	static std::string unquote(const std::string &text)
	{
		std::string out;
		size_t i;
		size_t end;

		if (text.size() < 2) return text;
		if (text[0] != '"' && text[0] != '\'') return text;
		end = text.size() - 1;
		for (i = 1; i < end; ++i)
		{
			if (text[i] == '\\' && i + 1 < end)
			{
				++i;
				switch (text[i])
				{
				case 'n': out += '\n'; break;
				case 't': out += '\t'; break;
				case 'r': out += '\r'; break;
				case '\\': out += '\\'; break;
				case '"': out += '"'; break;
				case '\'': out += '\''; break;
				default: out += text[i]; break;
				}
			}
			else
			{
				out += text[i];
			}
		}
		return out;
	}

	static bool value_equal(const n_keyword::Cvalue &a, const n_keyword::Cvalue &b)
	{
		if (a.is_number() && b.is_number()) return a.as_real() == b.as_real();
		if (a.kind != b.kind) return false;
		switch (a.kind)
		{
		case n_keyword::ValueKind::none: return true;
		case n_keyword::ValueKind::boolean: return a.b == b.b;
		case n_keyword::ValueKind::string: return a.s == b.s;
		default: return false;
		}
	}

	Ckeyword_exec::Ckeyword_exec(n_keyword::Ccontext *parent) : n_keyword::Ccontext(parent)
	{
		this->eval_count = 0;
		this->exec_count = 0;
		this->trace = 0;
	}

	Ckeyword_exec::~Ckeyword_exec()
	{
	}

	Ckeyword_node *Ckeyword_exec::as_node(void *p)
	{
		return (Ckeyword_node *)p;
	}

	int Ckeyword_exec::node_child_count()
	{
		return this->node_child_count(this->current);
	}

	void *Ckeyword_exec::node_child(int index)
	{
		return this->node_child(this->current, index);
	}

	const char *Ckeyword_exec::node_child_kind(int index)
	{
		return this->node_child_kind(this->current, index);
	}

	const char *Ckeyword_exec::node_child_value(int index)
	{
		return this->node_child_value(this->current, index);
	}

	int Ckeyword_exec::node_child_count(void *node)
	{
		Ckeyword_node *n = this->as_node(node);
		return n ? n->child_count() : 0;
	}

	void *Ckeyword_exec::node_child(void *node, int index)
	{
		Ckeyword_node *n = this->as_node(node);
		if (!n) return nullptr;
		return n->child(index);
	}

	const char *Ckeyword_exec::node_child_kind(void *node, int index)
	{
		Ckeyword_node *n = this->as_node(node);
		if (!n) return "";
		Ckeyword_node *c = n->child(index);
		return c ? c->kind.c_str() : "";
	}

	const char *Ckeyword_exec::node_child_value(void *node, int index)
	{
		Ckeyword_node *n = this->as_node(node);
		if (!n) return "";
		Ckeyword_node *c = n->child(index);
		return c ? c->value.c_str() : "";
	}

	const char *Ckeyword_exec::node_kind()
	{
		Ckeyword_node *n = this->as_node(this->current);
		return n ? n->kind.c_str() : "";
	}

	const char *Ckeyword_exec::node_value()
	{
		Ckeyword_node *n = this->as_node(this->current);
		return n ? n->value.c_str() : "";
	}

	int Ckeyword_exec::eval(void *p, n_keyword::Cvalue &out)
	{
		Ckeyword_node *n = this->as_node(p);
		void *save = this->current;
		int rc = 0;

		if (!n) { out = n_keyword::Cvalue::make_none(); return 0; }
		if (0 != this->tick()) return 1;
		++this->eval_count;
		this->current = p;
		out = n_keyword::Cvalue::make_none();

		if (n->kind == "Number")
		{
			if (is_number_text(n->value)) out = n_keyword::Cvalue::make_real(strtod(n->value.c_str(), nullptr));
			else out = n_keyword::Cvalue::make_int((long long)strtoll(n->value.c_str(), nullptr, 0));
		}
		else if (n->kind == "String")
		{
			out = n_keyword::Cvalue::make_string(unquote(n->value));
		}
		else if (n->kind == "Bool")
		{
			out = n_keyword::Cvalue::make_bool(n->value == "true" || n->value == "True");
		}
		else if (n->kind == "Ident")
		{
			rc = this->eval_ident(n, out);
		}
		else if (n->kind == "Binary")
		{
			rc = this->eval_binary(n, out);
		}
		else if (n->kind == "Unary")
		{
			rc = this->eval_unary(n, out);
		}
		else if (n->kind == "Assign")
		{
			n_keyword::Cvalue v;
			if (n->child_count() < 2) rc = this->error("assign needs two operands");
			else
			{
				rc = this->eval(n->child(1), v);
				if (0 == rc) rc = this->assign(n->child(0), v);
				out = v;
			}
		}
		else if (n->kind == "ExprStmt")
		{
			if (n->child_count() > 0) rc = this->eval(n->child(0), out);
		}
		else if (n->kind == "Call")
		{
			rc = this->eval_call(n, out);
		}
		else if (n->kind == "Index")
		{
			rc = this->eval_index(n, out);
		}
		else if (n->kind == "Member")
		{
			rc = this->eval_member(n, out);
		}
		else if (n->kind == "New")
		{
			if (n->keyword)
			{
				rc = n->keyword->execute(this);
				out = this->result;
				if (0 == rc && out.kind == n_keyword::ValueKind::object && out.fields.find("__class") != out.fields.end())
				{
					std::vector<n_keyword::Cvalue> args;
					int i;
					std::string cls = out.fields["__class"].as_string();
					Cclass_method ctor;
					for (i = 0; i < n->child_count(); ++i)
					{
						n_keyword::Cvalue v;
						if (0 != this->eval(n->child(i), v)) { rc = 1; break; }
						args.push_back(v);
					}
					if (0 == rc && this->find_class_method(cls, "__construct", ctor))
					{
						n_keyword::Cvalue dummy;
						rc = this->call_method(out, "__construct", args, dummy);
					}
					else if (0 == rc && this->find_class_method(cls, "__init__", ctor))
					{
						n_keyword::Cvalue dummy;
						rc = this->call_method(out, "__init__", args, dummy);
					}
				}
			}
			else rc = this->error("new keyword is not bound");
		}
		else if (n->kind == "Lambda")
		{
			std::vector<std::string> params;
			int i;
			for (i = 0; i + 1 < n->child_count(); ++i)
			{
				if (n->child(i) && n->child(i)->kind == "Param") params.push_back(n->child(i)->value);
			}
			if (n->child_count() < 1) rc = this->error("lambda has no body");
			else
			{
				Cfunction *f = this->make_lambda(params, n->child(n->child_count() - 1));
				out = n_keyword::Cvalue::make_function(f);
			}
		}
		else if (n->kind == "Array")
		{
			int i;
			out = n_keyword::Cvalue::make_array();
			for (i = 0; i < n->child_count(); ++i)
			{
				n_keyword::Cvalue item;
				if (0 != this->eval(n->child(i), item)) { rc = 1; break; }
				out.items.push_back(item);
			}
		}
		else if (n->kind == "ArraySize")
		{
			if (n->child_count() > 0) rc = this->eval(n->child(0), out);
		}
		else if (n->kind == "Empty")
		{
			out = n_keyword::Cvalue::make_none();
		}
		else if (n->kind == "Error")
		{
			rc = this->error("parse error node");
		}
		else if (n->keyword)
		{
			rc = n->keyword->execute(this);
			out = n->keyword->result;
		}
		else
		{
			rc = this->gap(n->kind);
			out = n_keyword::Cvalue::make_none();
		}

		n->result = out;
		this->result = out;
		this->current = save;
		return rc;
	}

	int Ckeyword_exec::exec_tree(Ckeyword_tree &tree)
	{
		if (!tree.language.empty()) this->language = tree.language;
		return this->exec(tree.root);
	}

	int Ckeyword_exec::exec(void *p)
	{
		Ckeyword_node *n = this->as_node(p);
		void *save = this->current;
		int rc = 0;
		int i;

		if (!n) return 0;
		if (0 != this->tick()) return 1;
		++this->exec_count;
		this->current = p;

		if (this->trace && n->keyword)
		{
			printf("[trace] depth=%d line=%d kind=%s keyword=%s\n",
				this->depth, n->line, n->kind.c_str(), n->keyword->alias.c_str());
		}

		if (n->kind == "Program")
		{
			rc = this->exec_sequence(n);
		}
		else if (n->kind == "Block")
		{
			rc = this->exec_block(n);
		}
		else if (n->kind == "Empty" || n->kind == "Case" || n->kind == "Default")
		{
			rc = 0;
		}
		else if (n->kind == "VarDecl" || n->kind == "FunctionDecl" || n->kind == "ClassDecl" ||
			n->kind == "EnumDecl" || n->kind == "TypedefDecl" || n->kind == "Constructor" ||
			n->kind == "Destructor")
		{
			if (n->keyword) rc = n->keyword->execute(this);
			else rc = this->gap(n->kind);
		}
		else if (n->kind == "If" || n->kind == "While" || n->kind == "For" || n->kind == "ForIn" ||
			n->kind == "DoWhile" || n->kind == "Switch" || n->kind == "Try" ||
			n->kind == "ForEach" ||
			n->kind == "Return" || n->kind == "Throw" || n->kind == "Assert" ||
			n->kind == "With" || n->kind == "Goto" || n->kind == "Delete" ||
			n->kind == "Break" || n->kind == "Continue" || n->kind == "Pass")
		{
			if (n->keyword) rc = n->keyword->execute(this);
			else rc = this->gap(n->kind);
		}
		else if (n->kind == "Assign" || n->kind == "ExprStmt")
		{
			n_keyword::Cvalue v;
			rc = this->eval(n, v);
		}
		else if (n->keyword)
		{
			rc = n->keyword->execute(this);
		}
		else
		{
			for (i = 0; i < n->child_count() && !this->stopped(); ++i)
			{
				rc = this->exec(n->child(i));
				if (0 != rc) break;
			}
		}

		if (n->keyword) n->result = n->keyword->result;
		if (this->trace && n->keyword)
		{
			printf("[trace] result=%s status=%d\n",
				n->keyword->result.to_string().c_str(), n->keyword->status);
		}
		this->current = save;
		return rc;
	}

	int Ckeyword_exec::exec_sequence(Ckeyword_node *n)
	{
		int i = 0;
		int rc = 0;

		while (i < n->child_count())
		{
			if (this->control == ControlFlow::goto_)
			{
				int target = -1;
				int j;
				for (j = 0; j < n->child_count(); ++j)
				{
					Ckeyword_node *c = n->child(j);
					if (c && c->kind == "Label" && c->value == this->goto_label)
					{
						target = j;
						break;
					}
				}
				if (target < 0) return this->error("label not found: " + this->goto_label);
				this->reset_control();
				i = target + 1;
				continue;
			}
			if (this->stopped()) break;
			rc = this->exec(n->child(i));
			if (0 != rc) break;
			++i;
		}
		return rc;
	}

	int Ckeyword_exec::exec_block(Ckeyword_node *n)
	{
		int rc = 0;
		bool python_scope = (this->language == "py" || this->language == "python");

		if (!python_scope) this->push_scope();
		rc = this->exec_sequence(n);
		if (!python_scope) this->pop_scope();
		return rc;
	}

	int Ckeyword_exec::eval_ident(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		if (0 == this->get(n->value, out))
		{
			if (out.kind == n_keyword::ValueKind::reference)
			{
				n_keyword::Cvalue target;
				if (0 != this->get(out.s, target)) return this->error("reference target not found: " + out.s);
				out = target;
			}
			return 0;
		}
		if (n->value == "true" || n->value == "True") { out = n_keyword::Cvalue::make_bool(true); return 0; }
		if (n->value == "false" || n->value == "False") { out = n_keyword::Cvalue::make_bool(false); return 0; }
		if (n->value == "nullptr" || n->value == "none" || n->value == "None" || n->value == "null")
		{
			out = n_keyword::Cvalue::make_none();
			return 0;
		}
		return this->error("undefined variable: " + n->value);
	}

	int Ckeyword_exec::apply_binary(const std::string &op, const n_keyword::Cvalue &a,
		const n_keyword::Cvalue &b, n_keyword::Cvalue &out)
	{
		if (op == "instanceof")
		{
			bool match = false;
			if (a.kind == n_keyword::ValueKind::object)
			{
				std::map<std::string, n_keyword::Cvalue>::const_iterator it = a.fields.find("__class");
				if (it != a.fields.end()) match = (it->second.as_string() == b.as_string());
			}
			else
			{
				match = (std::string(a.type_name()) == b.as_string());
			}
			out = n_keyword::Cvalue::make_bool(match);
			return 0;
		}
		if (op == "+")
		{
			if (a.kind == n_keyword::ValueKind::string || b.kind == n_keyword::ValueKind::string)
				out = n_keyword::Cvalue::make_string(a.as_string() + b.as_string());
			else if (a.kind == n_keyword::ValueKind::integer && b.kind == n_keyword::ValueKind::integer)
				out = n_keyword::Cvalue::make_int(a.i + b.i);
			else out = n_keyword::Cvalue::make_real(a.as_real() + b.as_real());
			return 0;
		}
		if (op == "-")
		{
			if (a.kind == n_keyword::ValueKind::integer && b.kind == n_keyword::ValueKind::integer)
				out = n_keyword::Cvalue::make_int(a.i - b.i);
			else out = n_keyword::Cvalue::make_real(a.as_real() - b.as_real());
			return 0;
		}
		if (op == "*")
		{
			if (a.kind == n_keyword::ValueKind::integer && b.kind == n_keyword::ValueKind::integer)
				out = n_keyword::Cvalue::make_int(a.i * b.i);
			else out = n_keyword::Cvalue::make_real(a.as_real() * b.as_real());
			return 0;
		}
		if (op == "/")
		{
			if ((a.is_number() && b.as_real() == 0.0) || (b.is_number() && b.as_real() == 0.0))
				return this->error("division by zero");
			if (a.kind == n_keyword::ValueKind::integer && b.kind == n_keyword::ValueKind::integer)
				out = n_keyword::Cvalue::make_int(a.i / b.i);
			else out = n_keyword::Cvalue::make_real(a.as_real() / b.as_real());
			return 0;
		}
		if (op == "%")
		{
			if (b.as_int() == 0) return this->error("modulo by zero");
			out = n_keyword::Cvalue::make_int(a.as_int() % b.as_int());
			return 0;
		}
		if (op == "==") { out = n_keyword::Cvalue::make_bool(value_equal(a, b)); return 0; }
		if (op == "!=") { out = n_keyword::Cvalue::make_bool(!value_equal(a, b)); return 0; }
		if (op == "<") { out = n_keyword::Cvalue::make_bool(a.as_real() < b.as_real()); return 0; }
		if (op == ">") { out = n_keyword::Cvalue::make_bool(a.as_real() > b.as_real()); return 0; }
		if (op == "<=") { out = n_keyword::Cvalue::make_bool(a.as_real() <= b.as_real()); return 0; }
		if (op == ">=") { out = n_keyword::Cvalue::make_bool(a.as_real() >= b.as_real()); return 0; }
		if (op == "&&" || op == "and") { out = n_keyword::Cvalue::make_bool(a.as_bool() && b.as_bool()); return 0; }
		if (op == "||" || op == "or") { out = n_keyword::Cvalue::make_bool(a.as_bool() || b.as_bool()); return 0; }
		if (op == "is") { out = n_keyword::Cvalue::make_bool(value_equal(a, b)); return 0; }
		if (op == "in")
		{
			bool found = false;
			size_t k;
			if (b.kind == n_keyword::ValueKind::array)
			{
				for (k = 0; k < b.items.size(); ++k)
				{
					if (value_equal(a, b.items[k])) { found = true; break; }
				}
			}
			else if (b.kind == n_keyword::ValueKind::string)
			{
				found = b.s.find(a.as_string()) != std::string::npos;
			}
			else if (b.kind == n_keyword::ValueKind::object)
			{
				found = b.fields.find(a.as_string()) != b.fields.end();
			}
			out = n_keyword::Cvalue::make_bool(found);
			return 0;
		}
		if (op == "&") { out = n_keyword::Cvalue::make_int(a.as_int() & b.as_int()); return 0; }
		if (op == "|") { out = n_keyword::Cvalue::make_int(a.as_int() | b.as_int()); return 0; }
		if (op == "^") { out = n_keyword::Cvalue::make_int(a.as_int() ^ b.as_int()); return 0; }
		if (op == "<<") { out = n_keyword::Cvalue::make_int(a.as_int() << b.as_int()); return 0; }
		if (op == ">>") { out = n_keyword::Cvalue::make_int(a.as_int() >> b.as_int()); return 0; }
		return this->error("unsupported binary operator: " + op);
	}

	int Ckeyword_exec::eval_binary(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		n_keyword::Cvalue a, b;
		int rc;

		if (n->child_count() < 2) return this->error("binary needs two operands");
		rc = this->eval(n->child(0), a);
		if (0 != rc) return rc;
		rc = this->eval(n->child(1), b);
		if (0 != rc) return rc;
		return this->apply_binary(n->value, a, b, out);
	}

	int Ckeyword_exec::eval_unary(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		n_keyword::Cvalue a;
		int rc;

		if (!n->child_count()) return this->error("unary needs one operand");
		if (n->value == "&")
		{
			Ckeyword_node *child = n->child(0);
			if (!child || child->kind != "Ident") return this->error("address-of expects a variable");
			out = n_keyword::Cvalue::make_pointer(child->value);
			return 0;
		}
		rc = this->eval(n->child(0), a);
		if (0 != rc) return rc;
		if (n->value == "*")
		{
			if (a.kind != n_keyword::ValueKind::pointer) return this->error("dereference expects pointer");
			if (0 != this->get(a.s, out)) return this->error("pointer target not found: " + a.s);
			return 0;
		}
		if (n->value == "-")
		{
			if (a.kind == n_keyword::ValueKind::integer) out = n_keyword::Cvalue::make_int(-a.i);
			else out = n_keyword::Cvalue::make_real(-a.as_real());
			return 0;
		}
		if (n->value == "+") { out = a; return 0; }
		if (n->value == "!" || n->value == "not") { out = n_keyword::Cvalue::make_bool(!a.as_bool()); return 0; }
		if (n->value == "~") { out = n_keyword::Cvalue::make_int(~a.as_int()); return 0; }
		return this->error("unsupported unary operator: " + n->value);
	}

	int Ckeyword_exec::assign(Ckeyword_node *lhs, const n_keyword::Cvalue &v)
	{
		if (!lhs) return this->error("assign target missing");
		if (lhs->kind == "Ident")
		{
			n_keyword::Cvalue old;
			if (0 == this->get(lhs->value, old) && old.kind == n_keyword::ValueKind::reference)
			{
				this->set(old.s, v);
				lhs->result = v;
				return 0;
			}
			this->set(lhs->value, v);
			lhs->result = v;
			return 0;
		}
		if (lhs->kind == "Unary" && lhs->value == "*")
		{
			n_keyword::Cvalue pointer;
			if (lhs->child_count() < 1) return this->error("dereference target missing");
			if (0 != this->eval(lhs->child(0), pointer)) return 1;
			if (pointer.kind != n_keyword::ValueKind::pointer) return this->error("dereference assign expects pointer");
			this->set(pointer.s, v);
			lhs->result = v;
			return 0;
		}
		if (lhs->kind == "Member")
		{
			n_keyword::Cvalue base;
			if (lhs->child_count() < 1) return this->error("member target needs object");
			if (0 != this->eval(lhs->child(0), base)) return 1;
			if (base.kind != n_keyword::ValueKind::object) return this->error("member assign expects object");
			base.fields[lhs->value] = v;
			return this->assign(lhs->child(0), base);
		}
		if (lhs->kind == "Index")
		{
			n_keyword::Cvalue base, index;
			if (lhs->child_count() < 2) return this->error("index target needs base/index");
			if (0 != this->eval(lhs->child(0), base)) return 1;
			if (0 != this->eval(lhs->child(1), index)) return 1;
			if (base.kind == n_keyword::ValueKind::array)
			{
				long long i = index.as_int();
				if (i < 0 || i >= (long long)base.items.size()) return this->error("array index out of range");
				base.items[(size_t)i] = v;
				return this->assign(lhs->child(0), base);
			}
			return this->error("index assign expects array");
		}
		return this->error("unsupported assign target: " + lhs->kind);
	}

	int Ckeyword_exec::eval_member(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		n_keyword::Cvalue base;
		std::map<std::string, n_keyword::Cvalue>::iterator it;

		if (!n || n->child_count() < 1) return this->error("member access needs object");
		if (0 != this->eval(n->child(0), base)) return 1;
		if (base.kind != n_keyword::ValueKind::object)
			return this->error("member access expects object: " + n->value);
		it = base.fields.find(n->value);
		if (it == base.fields.end()) return this->error("unknown field: " + n->value);
		out = it->second;
		return 0;
	}

	int Ckeyword_exec::eval_index(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		n_keyword::Cvalue base, index;
		int rc;

		if (n->child_count() < 2) return this->error("index needs base/index");
		rc = this->eval(n->child(0), base);
		if (0 != rc) return rc;
		rc = this->eval(n->child(1), index);
		if (0 != rc) return rc;
		if (base.kind == n_keyword::ValueKind::array)
		{
			long long i = index.as_int();
			if (i < 0 || i >= (long long)base.items.size()) return this->error("array index out of range");
			out = base.items[(size_t)i];
			return 0;
		}
		if (base.kind == n_keyword::ValueKind::string)
		{
			long long i = index.as_int();
			if (i < 0 || i >= (long long)base.s.size()) return this->error("string index out of range");
			out = n_keyword::Cvalue::make_string(std::string(1, base.s[(size_t)i]));
			return 0;
		}
		return this->error("index expects array or string");
	}

	int Ckeyword_exec::eval_call(Ckeyword_node *n, n_keyword::Cvalue &out)
	{
		std::vector<n_keyword::Cvalue> args;
		int i;
		int start = 0;

		if (n->child_count() > 0 && n->child(0) && n->child(0)->kind == "Member" &&
			n->value == n->child(0)->value)
		{
			Ckeyword_node *member = n->child(0);
			n_keyword::Cvalue object;
			int rc;
			if (member->child_count() < 1) return this->error("method call needs object");
			if (0 != this->eval(member->child(0), object)) return 1;
			for (i = 1; i < n->child_count(); ++i)
			{
				n_keyword::Cvalue v;
				if (0 != this->eval(n->child(i), v)) return 1;
				args.push_back(v);
			}
			rc = this->call_method(object, member->value, args, out);
			if (0 == rc) rc = this->assign(member->child(0), object);
			return rc;
		}
		for (i = start; i < n->child_count(); ++i)
		{
			n_keyword::Cvalue v;
			if (0 != this->eval(n->child(i), v)) return 1;
			args.push_back(v);
		}
		return this->call_function(n->value, args, out);
	}

	int Ckeyword_exec::call_method(n_keyword::Cvalue &object, const std::string &name,
		std::vector<n_keyword::Cvalue> &args, n_keyword::Cvalue &out)
	{
		std::string cls;
		Cclass_method method;
		Ckeyword_exec *child;
		std::map<std::string, n_keyword::Cvalue>::iterator it;
		size_t i;
		size_t offset = 0;
		bool python_method = (this->language == "py" || this->language == "python");
		bool php_method = (this->language == "php");

		if (object.kind != n_keyword::ValueKind::object) return this->error("method call expects object");
		it = object.fields.find("__class");
		if (it == object.fields.end()) return this->error("object has no class");
		cls = it->second.as_string();
		if (!this->find_class_method(cls, name, method)) return this->error("undefined method: " + cls + "." + name);
		if (python_method && !method.params.empty() && method.params[0] == "self") offset = 1;
		if (args.size() + offset != method.params.size()) return this->error("method argument count mismatch: " + name);
		if (this->depth >= this->max_depth) return this->error("call depth exceeded");
		child = new Ckeyword_exec(this);
		child->language = this->language;
		for (it = object.fields.begin(); it != object.fields.end(); ++it)
		{
			if (it->first == "__class") continue;
			child->declare(it->first, it->second);
		}
		if (offset) child->declare("self", object);
		if (php_method) child->declare("$this", object);
		for (i = offset; i < method.params.size(); ++i) child->declare(method.params[i], args[i - offset]);
		child->exec(method.body);
		if (child->control == ControlFlow::return_) out = child->return_value;
		else if (child->control == ControlFlow::error)
		{
			this->output += child->output;
			this->steps += child->steps;
			child->output.clear();
			delete child;
			return this->error("method failed: " + name);
		}
		else out = n_keyword::Cvalue::make_none();
		for (it = object.fields.begin(); it != object.fields.end(); ++it)
		{
			n_keyword::Cvalue v;
			if (it->first == "__class") continue;
			if (0 == child->get(it->first, v)) object.fields[it->first] = v;
		}
		if (offset)
		{
			n_keyword::Cvalue self;
			if (0 == child->get("self", self) && self.kind == n_keyword::ValueKind::object) object = self;
		}
		if (php_method)
		{
			n_keyword::Cvalue self;
			if (0 == child->get("$this", self) && self.kind == n_keyword::ValueKind::object) object = self;
		}
		this->output += child->output;
		this->steps += child->steps;
		child->output.clear();
		delete child;
		return 0;
	}

	int Ckeyword_exec::call_builtin(const std::string &name, std::vector<n_keyword::Cvalue> &args,
		n_keyword::Cvalue &out)
	{
		size_t i;

		if (name == "assert")
		{
			if (args.empty() || !args[0].as_bool()) return this->error("assertion failed");
			out = n_keyword::Cvalue::make_bool(true);
			return 0;
		}
		if (name == "sizeof")
		{
			if (args.empty()) { out = n_keyword::Cvalue::make_int(0); return 0; }
			if (args[0].kind == n_keyword::ValueKind::boolean ||
				args[0].kind == n_keyword::ValueKind::string)
				out = n_keyword::Cvalue::make_int((long long)args[0].size());
			else if (args[0].kind == n_keyword::ValueKind::real)
				out = n_keyword::Cvalue::make_int(8);
			else
				out = n_keyword::Cvalue::make_int(8);
			return 0;
		}
		if (name == "print" || name == "println" || name == "write")
		{
			std::string text;
			for (i = 0; i < args.size(); ++i)
			{
				if (i) text += " ";
				text += args[i].as_string();
			}
			if (name != "write") text += "\n";
			this->emit(text);
			out = n_keyword::Cvalue::make_none();
			return 0;
		}
		if (name == "len")
		{
			out = n_keyword::Cvalue::make_int(args.empty() ? 0 : (long long)args[0].size());
			return 0;
		}
		if (name == "str") { out = n_keyword::Cvalue::make_string(args.empty() ? "" : args[0].as_string()); return 0; }
		if (name == "int") { out = n_keyword::Cvalue::make_int(args.empty() ? 0 : args[0].as_int()); return 0; }
		if (name == "float") { out = n_keyword::Cvalue::make_real(args.empty() ? 0.0 : args[0].as_real()); return 0; }
		if (name == "bool") { out = n_keyword::Cvalue::make_bool(args.empty() ? false : args[0].as_bool()); return 0; }
		if (name == "type") { out = n_keyword::Cvalue::make_string(args.empty() ? "none" : args[0].type_name()); return 0; }
		if (name == "abs")
		{
			if (args.empty()) out = n_keyword::Cvalue::make_int(0);
			else if (args[0].kind == n_keyword::ValueKind::integer)
			{
				long long v = args[0].i;
				out = n_keyword::Cvalue::make_int(v < 0 ? -v : v);
			}
			else
			{
				double v = args[0].as_real();
				out = n_keyword::Cvalue::make_real(v < 0 ? -v : v);
			}
			return 0;
		}
		if (name == "min" || name == "max")
		{
			if (args.size() < 2) return this->error(name + " expects two arguments");
			if (name == "min") out = args[0].as_real() < args[1].as_real() ? args[0] : args[1];
			else out = args[0].as_real() > args[1].as_real() ? args[0] : args[1];
			return 0;
		}
		if (name == "range")
		{
			long long n = args.empty() ? 0 : args[0].as_int();
			long long k;
			out = n_keyword::Cvalue::make_array();
			for (k = 0; k < n; ++k) out.items.push_back(n_keyword::Cvalue::make_int(k));
			return 0;
		}
		return 1;
	}

	int Ckeyword_exec::call_lambda(Cfunction *f, std::vector<n_keyword::Cvalue> &args, n_keyword::Cvalue &out)
	{
		Ckeyword_exec *child;
		size_t i;
		int rc = 0;

		if (!f || !f->body) return this->error("lambda has no body");
		if (args.size() != f->params.size()) return this->error("lambda argument count mismatch");
		if (this->depth >= this->max_depth) return this->error("call depth exceeded");
		child = new Ckeyword_exec(this);
		child->language = this->language;
		for (i = 0; i < f->params.size(); ++i) child->declare(f->params[i], args[i]);
		if (f->is_expression) rc = child->eval(f->body, out);
		else
		{
			child->exec(f->body);
			if (child->control == n_keyword::ControlFlow::return_) out = child->return_value;
			else if (child->control == n_keyword::ControlFlow::error) rc = 1;
			else out = n_keyword::Cvalue::make_none();
		}
		this->output += child->output;
		this->steps += child->steps;
		child->output.clear();
		delete child;
		++f->call_count;
		f->result = out;
		return rc;
	}

	int Ckeyword_exec::call_function(const std::string &name, std::vector<n_keyword::Cvalue> &args,
		n_keyword::Cvalue &out)
	{
		int builtin = this->call_builtin(name, args, out);
		std::map<std::string, n_keyword::Cfunction*>::iterator it;
		n_keyword::Cfunction *f;
		Ckeyword_exec *child;
		size_t i;

		if (0 == builtin) return 0;
		if (this->control == n_keyword::ControlFlow::error) return 1;
		{
			n_keyword::Cvalue callee;
			if (0 == this->get(name, callee) && callee.kind == n_keyword::ValueKind::function && callee.fn)
				return this->call_lambda((Cfunction *)callee.fn, args, out);
		}
		if (this->has_class(name))
		{
			n_keyword::Cvalue object = this->make_object(name);
			Cclass_method init;
			if (this->find_class_method(name, "__init__", init))
			{
				n_keyword::Cvalue dummy;
				if (0 != this->call_method(object, "__init__", args, dummy)) return 1;
			}
			out = object;
			return 0;
		}
		if (!this->functions) return this->error("no function table");
		it = this->functions->find(name);
		if (it == this->functions->end()) return this->error("undefined function: " + name);
		f = it->second;
		if (!f || !f->body) return this->error("function has no body: " + name);
		if (args.size() < f->params.size())//Round 082: fill parameter defaults
		{
			size_t i;
			for (i = args.size(); i < f->params.size(); ++i)
			{
				n_keyword::Cvalue dv;
				if (i >= f->defaults.size() || !f->defaults[i])
					return this->error("argument count mismatch: " + name);
				if (0 != this->eval((Ckeyword_node *)f->defaults[i], dv)) return 1;
				args.push_back(dv);
			}
		}
		if (args.size() != f->params.size())
			return this->error("argument count mismatch: " + name);
		if (this->depth >= this->max_depth) return this->error("call depth exceeded");
		child = new Ckeyword_exec(this);
		child->language = this->language;
		for (i = 0; i < f->params.size(); ++i) child->declare(f->params[i], args[i]);
		child->exec(f->body);
		if (child->control == n_keyword::ControlFlow::return_)
		{
			out = child->return_value;
		}
		else if (child->control == n_keyword::ControlFlow::error)
		{
			this->output += child->output;
			this->steps += child->steps;
			child->output.clear();
			delete child;
			return this->error("function failed: " + name);
		}
		else
		{
			out = n_keyword::Cvalue::make_none();
		}
		this->output += child->output;
		this->steps += child->steps;
		child->output.clear();
		delete child;
		++f->call_count;
		f->result = out;
		return 0;
	}
}

//#define KEYWORD_EXEC_TEST 0//1
#if KEYWORD_EXEC_TEST
int main()
{
	//Ckeyword_exec requires a Ckeyword_tree; see ai/interpret/validation
	return 0;
}
#endif
