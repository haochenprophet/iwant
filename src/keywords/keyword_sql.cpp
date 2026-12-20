#include "keyword_sql.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace n_keyword {

	//-------------- SQL token --------------

	enum class SqlTokKind
	{
		word = 0,
		number,
		string,
		symbol,
		end,
	};

	struct SqlToken
	{
		SqlTokKind kind;
		std::string text;
	};

	static std::string lower_text(const std::string &s)
	{
		std::string out = s;
		size_t i;
		for (i = 0; i < out.size(); ++i) out[i] = (char)tolower((unsigned char)out[i]);
		return out;
	}

	static bool is_word_char(char c)
	{
		return isalnum((unsigned char)c) || c == '_' || c == '$';
	}

	static int tokenize(const std::string &src, std::vector<SqlToken> &out)
	{
		size_t i = 0;
		while (i < src.size())
		{
			char c = src[i];
			if (isspace((unsigned char)c)) { ++i; continue; }
			if (c == '-' && i + 1 < src.size() && src[i + 1] == '-')
			{
				while (i < src.size() && src[i] != '\n') ++i;
				continue;
			}
			if (c == '/' && i + 1 < src.size() && src[i + 1] == '*')
			{
				i += 2;
				while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) ++i;
				if (i + 1 < src.size()) i += 2;
				continue;
			}
			if (c == '\'' || c == '"')
			{
				char q = c;
				SqlToken t;
				t.kind = SqlTokKind::string;
				++i;
				while (i < src.size())
				{
					if (src[i] == q)
					{
						if (i + 1 < src.size() && src[i + 1] == q) { t.text += q; i += 2; continue; }
						++i;
						break;
					}
					if (src[i] == '\\' && i + 1 < src.size())
					{
						++i;
						switch (src[i])
						{
						case 'n': t.text += '\n'; break;
						case 't': t.text += '\t'; break;
						default: t.text += src[i]; break;
						}
						++i;
						continue;
					}
					t.text += src[i++];
				}
				out.push_back(t);
				continue;
			}
			if (isdigit((unsigned char)c))
			{
				SqlToken t;
				t.kind = SqlTokKind::number;
				while (i < src.size() && (isdigit((unsigned char)src[i]) || src[i] == '.'))
					t.text += src[i++];
				out.push_back(t);
				continue;
			}
			if (is_word_char(c))
			{
				SqlToken t;
				t.kind = SqlTokKind::word;
				while (i < src.size() && is_word_char(src[i])) t.text += src[i++];
				out.push_back(t);
				continue;
			}
			{
				SqlToken t;
				t.kind = SqlTokKind::symbol;
				t.text += c;
				++i;
				if (i < src.size())
				{
					char n = src[i];
					if ((c == '<' && (n == '=' || n == '>')) ||
						(c == '>' && n == '=') ||
						(c == '!' && n == '=') ||
						(c == '=' && n == '='))
					{
						t.text += n;
						++i;
					}
				}
				out.push_back(t);
			}
		}
		{
			SqlToken t;
			t.kind = SqlTokKind::end;
			out.push_back(t);
		}
		return 0;
	}

	//-------------- table / database --------------

	class Csql_table
	{
	public:
		std::string name;
		std::vector<std::string> columns;
		std::vector<std::string> types;
		std::vector<std::vector<Cvalue> > rows;
	public:
		int index_of(const std::string &col) const
		{
			std::string want = lower_text(col);
			std::string suffix = "." + want;
			size_t i;
			int found = -1;
			for (i = 0; i < this->columns.size(); ++i)
			{
				std::string have = lower_text(this->columns[i]);
				if (have == want) return (int)i;
				if (have.size() > suffix.size() &&
					have.compare(have.size() - suffix.size(), suffix.size(), suffix) == 0)
				{
					if (found >= 0) return -1;//ambiguous unqualified name
					found = (int)i;
				}
			}
			return found;
		}
		Cvalue default_value(const std::string &type) const
		{
			std::string t = lower_text(type);
			if (t == "text" || t == "string" || t == "varchar" || t == "char")
				return Cvalue::make_string("");
			if (t == "real" || t == "float" || t == "double")
				return Cvalue::make_real(0.0);
			if (t == "bool" || t == "boolean")
				return Cvalue::make_bool(false);
			return Cvalue::make_int(0);
		}
		std::vector<Cvalue> blank_row() const
		{
			std::vector<Cvalue> row;
			size_t i;
			for (i = 0; i < this->columns.size(); ++i) row.push_back(this->default_value(this->types[i]));
			return row;
		}
	};

	class Csql_db
	{
	public:
		std::map<std::string, Csql_table*> tables;
		std::vector<Csql_table*> views;
		std::map<std::string, Csql_table*> backup;
		bool in_transaction;
	public:
		Csql_db() : in_transaction(false) {}
		~Csql_db()
		{
			std::map<std::string, Csql_table*>::iterator it;
			for (it = this->tables.begin(); it != this->tables.end(); ++it) delete it->second;
			this->tables.clear();
			for (size_t i = 0; i < this->views.size(); ++i) delete this->views[i];
			this->views.clear();
			for (it = this->backup.begin(); it != this->backup.end(); ++it) delete it->second;
			this->backup.clear();
		}
		Csql_table *clone_table(const Csql_table *src)
		{
			Csql_table *t = new Csql_table();
			t->name = src->name;
			t->columns = src->columns;
			t->types = src->types;
			t->rows = src->rows;
			return t;
		}
		int begin()
		{
			std::map<std::string, Csql_table*>::iterator it;
			if (this->in_transaction) return 1;
			for (it = this->tables.begin(); it != this->tables.end(); ++it)
				this->backup[it->first] = this->clone_table(it->second);
			this->in_transaction = true;
			return 0;
		}
		int commit()
		{
			std::map<std::string, Csql_table*>::iterator it;
			if (!this->in_transaction) return 1;
			for (it = this->backup.begin(); it != this->backup.end(); ++it) delete it->second;
			this->backup.clear();
			this->in_transaction = false;
			return 0;
		}
		int rollback()
		{
			std::map<std::string, Csql_table*>::iterator it;
			if (!this->in_transaction) return 1;
			for (it = this->tables.begin(); it != this->tables.end(); ++it) delete it->second;
			this->tables.clear();
			for (size_t i = 0; i < this->views.size(); ++i) delete this->views[i];
			this->views.clear();
			this->tables = this->backup;
			this->backup.clear();
			this->in_transaction = false;
			return 0;
		}
		Csql_table *find(const std::string &name)
		{
			std::map<std::string, Csql_table*>::iterator it = this->tables.find(lower_text(name));
			return it == this->tables.end() ? nullptr : it->second;
		}
		Csql_table *create(const std::string &name)
		{
			Csql_table *t = new Csql_table();
			t->name = name;
			this->tables[lower_text(name)] = t;
			return t;
		}
		Csql_table *add_view(Csql_table *t)
		{
			this->views.push_back(t);
			return t;
		}
	};

	//-------------- expression parser --------------

	class Csql_parser
	{
	public:
		std::vector<SqlToken> tokens;
		size_t pos;
		Csql_db *db;
		std::string *out;
		const std::vector<Cvalue> *row;
		const Csql_table *table;
		int errors;
	public:
		Csql_parser(Csql_db *d, std::string *o) : pos(0), db(d), out(o), row(nullptr), table(nullptr), errors(0) {}
		const SqlToken *peek() { return this->pos < this->tokens.size() ? &this->tokens[this->pos] : nullptr; }
		bool is_word(const char *w)
		{
			const SqlToken *t = this->peek();
			return t && t->kind == SqlTokKind::word && lower_text(t->text) == lower_text(w);
		}
		bool is_sym(const char *s)
		{
			const SqlToken *t = this->peek();
			return t && t->kind == SqlTokKind::symbol && t->text == s;
		}
		bool accept_word(const char *w)
		{
			if (!this->is_word(w)) return false;
			++this->pos;
			return true;
		}
		bool accept_sym(const char *s)
		{
			if (!this->is_sym(s)) return false;
			++this->pos;
			return true;
		}
		void expect_sym(const char *s)
		{
			if (!this->accept_sym(s)) ++this->errors;
		}
		std::string expect_name()
		{
			const SqlToken *t = this->peek();
			if (!t || t->kind != SqlTokKind::word) { ++this->errors; return std::string(); }
			++this->pos;
			return t->text;
		}
		std::string parse_column_name()
		{
			std::string name = this->expect_name();
			while (this->accept_sym("."))
			{
				std::string part = this->expect_name();
				if (part.empty()) break;
				name += ".";
				name += part;
			}
			return name;
		}
		int parse_statement();
		int parse_create();
		int parse_insert();
		int parse_select();
		int parse_update();
		int parse_delete();
		int eval_expr(Cvalue &out) { return this->parse_or(out); }
		int parse_or(Cvalue &out);
		int parse_and(Cvalue &out);
		int parse_not(Cvalue &out);
		int parse_cmp(Cvalue &out);
		int parse_add(Cvalue &out);
		int parse_mul(Cvalue &out);
		int parse_primary(Cvalue &out);
		int eval_range(size_t begin, size_t end, Cvalue &out);
		Csql_table *make_join_table(Csql_table *left, const std::string &left_name,
			bool left_qualified, Csql_table *right, const std::string &right_name);
		int fill_join_table(Csql_table *joined, Csql_table *left, Csql_table *right,
			size_t on_begin, size_t on_end, bool keep_left);
		Cvalue column_value(const std::string &name);
		std::string emit_value(const Cvalue &v);
		void emit_row(const std::vector<Cvalue> &r);
	};

	Cvalue Csql_parser::column_value(const std::string &name)
	{
		int idx;
		if (!this->table || !this->row) return Cvalue::make_none();
		idx = this->table->index_of(name);
		if (idx < 0 || idx >= (int)this->row->size()) return Cvalue::make_none();
		return (*this->row)[(size_t)idx];
	}

	std::string Csql_parser::emit_value(const Cvalue &v)
	{
		if (v.kind == ValueKind::none) return "NULL";
		return v.to_string();
	}

	void Csql_parser::emit_row(const std::vector<Cvalue> &r)
	{
		size_t i;
		std::string line = "sql_row=";
		for (i = 0; i < r.size(); ++i)
		{
			if (i) line += "|";
			line += this->emit_value(r[i]);
		}
		*this->out += line;
		*this->out += "\n";
	}

	int Csql_parser::parse_primary(Cvalue &out)
	{
		const SqlToken *t = this->peek();
		if (!t || t->kind == SqlTokKind::end) { ++this->errors; return 1; }
		if (t->kind == SqlTokKind::number)
		{
			if (t->text.find('.') != std::string::npos) out = Cvalue::make_real(strtod(t->text.c_str(), nullptr));
			else out = Cvalue::make_int((long long)strtoll(t->text.c_str(), nullptr, 10));
			++this->pos;
			return 0;
		}
		if (t->kind == SqlTokKind::string)
		{
			out = Cvalue::make_string(t->text);
			++this->pos;
			return 0;
		}
		if (t->kind == SqlTokKind::symbol && t->text == "(")
		{
			++this->pos;
			if (0 != this->parse_or(out)) return 1;
			this->expect_sym(")");
			return 0;
		}
		if (t->kind == SqlTokKind::word)
		{
			std::string name = t->text;
			std::string w = lower_text(t->text);
			++this->pos;
			while (this->accept_sym("."))
			{
				std::string part = this->expect_name();
				if (part.empty()) break;
				name += ".";
				name += part;
			}
			if (w == "null") { out = Cvalue::make_none(); return 0; }
			if (w == "true") { out = Cvalue::make_bool(true); return 0; }
			if (w == "false") { out = Cvalue::make_bool(false); return 0; }
			out = this->column_value(name);
			return 0;
		}
		++this->errors;
		return 1;
	}

	int Csql_parser::parse_mul(Cvalue &out)
	{
		if (0 != this->parse_primary(out)) return 1;
		while (this->is_sym("*") || this->is_sym("/") || this->is_sym("%"))
		{
			std::string op = this->peek()->text;
			Cvalue rhs;
			++this->pos;
			if (0 != this->parse_primary(rhs)) return 1;
			if (op == "*")
			{
				if (out.kind == ValueKind::integer && rhs.kind == ValueKind::integer) out = Cvalue::make_int(out.i * rhs.i);
				else out = Cvalue::make_real(out.as_real() * rhs.as_real());
			}
			else if (op == "/")
			{
				if (rhs.as_real() == 0.0) { ++this->errors; return 1; }
				out = Cvalue::make_real(out.as_real() / rhs.as_real());
			}
			else
			{
				if (rhs.as_int() == 0) { ++this->errors; return 1; }
				out = Cvalue::make_int(out.as_int() % rhs.as_int());
			}
		}
		return 0;
	}

	int Csql_parser::parse_add(Cvalue &out)
	{
		if (0 != this->parse_mul(out)) return 1;
		while (this->is_sym("+") || this->is_sym("-"))
		{
			std::string op = this->peek()->text;
			Cvalue rhs;
			++this->pos;
			if (0 != this->parse_mul(rhs)) return 1;
			if (out.kind == ValueKind::string || rhs.kind == ValueKind::string)
				out = Cvalue::make_string(out.as_string() + rhs.as_string());
			else if (out.kind == ValueKind::integer && rhs.kind == ValueKind::integer)
				out = Cvalue::make_int(op == "+" ? out.i + rhs.i : out.i - rhs.i);
			else
				out = Cvalue::make_real(op == "+" ? out.as_real() + rhs.as_real() : out.as_real() - rhs.as_real());
		}
		return 0;
	}

	int Csql_parser::parse_cmp(Cvalue &out)
	{
		if (0 != this->parse_add(out)) return 1;
		if (this->is_word("is"))
		{
			bool negate = false;
			++this->pos;
			if (this->accept_word("not")) negate = true;
			if (!this->accept_word("null")) { ++this->errors; return 1; }
			out = Cvalue::make_bool(negate ? !out.is_none() : out.is_none());
			return 0;
		}
		if (this->is_sym("=") || this->is_sym("==") || this->is_sym("!=") || this->is_sym("<>") ||
			this->is_sym("<") || this->is_sym(">") || this->is_sym("<=") || this->is_sym(">="))
		{
			std::string op = this->peek()->text;
			Cvalue rhs;
			++this->pos;
			if (0 != this->parse_add(rhs)) return 1;
			if (op == "=" || op == "==") out = Cvalue::make_bool(out.to_string() == rhs.to_string());
			else if (op == "!=" || op == "<>") out = Cvalue::make_bool(out.to_string() != rhs.to_string());
			else if (op == "<") out = Cvalue::make_bool(out.as_real() < rhs.as_real());
			else if (op == ">") out = Cvalue::make_bool(out.as_real() > rhs.as_real());
			else if (op == "<=") out = Cvalue::make_bool(out.as_real() <= rhs.as_real());
			else out = Cvalue::make_bool(out.as_real() >= rhs.as_real());
		}
		return 0;
	}

	int Csql_parser::parse_not(Cvalue &out)
	{
		if (this->accept_word("not"))
		{
			if (0 != this->parse_not(out)) return 1;
			out = Cvalue::make_bool(!out.as_bool());
			return 0;
		}
		return this->parse_cmp(out);
	}

	int Csql_parser::parse_and(Cvalue &out)
	{
		if (0 != this->parse_not(out)) return 1;
		while (this->accept_word("and"))
		{
			Cvalue rhs;
			if (0 != this->parse_not(rhs)) return 1;
			out = Cvalue::make_bool(out.as_bool() && rhs.as_bool());
		}
		return 0;
	}

	int Csql_parser::parse_or(Cvalue &out)
	{
		if (0 != this->parse_and(out)) return 1;
		while (this->accept_word("or"))
		{
			Cvalue rhs;
			if (0 != this->parse_and(rhs)) return 1;
			out = Cvalue::make_bool(out.as_bool() || rhs.as_bool());
		}
		return 0;
	}

	//-------------- statements --------------

	int Csql_parser::parse_create()
	{
		std::string name;
		Csql_table *t;
		if (!this->accept_word("create")) { ++this->errors; return 1; }
		if (!this->accept_word("table")) { ++this->errors; return 1; }
		name = this->expect_name();
		if (name.empty()) return 1;
		if (this->db->find(name)) { ++this->errors; return 1; }
		t = this->db->create(name);
		if (!this->accept_sym("(")) { ++this->errors; return 1; }
		while (this->peek() && this->peek()->kind != SqlTokKind::end && !this->is_sym(")"))
		{
			std::string col = this->expect_name();
			std::string type = this->expect_name();
			if (col.empty() || type.empty()) return 1;
			t->columns.push_back(col);
			t->types.push_back(type);
			while (this->peek() && !this->is_sym(",") && !this->is_sym(")")) ++this->pos;
			if (!this->accept_sym(",")) break;
		}
		this->expect_sym(")");
		*this->out += "sql_created=" + name + "\n";
		return this->errors ? 1 : 0;
	}

	int Csql_parser::parse_insert()
	{
		std::string name;
		Csql_table *t;
		std::vector<int> cols;
		int inserted = 0;
		if (!this->accept_word("insert")) { ++this->errors; return 1; }
		if (!this->accept_word("into")) { ++this->errors; return 1; }
		name = this->expect_name();
		t = this->db->find(name);
		if (!t) { ++this->errors; return 1; }
		if (this->accept_sym("("))
		{
			while (this->peek() && !this->is_sym(")"))
			{
				std::string c = this->expect_name();
				int idx = t->index_of(c);
				if (idx < 0) { ++this->errors; return 1; }
				cols.push_back(idx);
				if (!this->accept_sym(",")) break;
			}
			this->expect_sym(")");
		}
		if (!this->accept_word("values")) { ++this->errors; return 1; }
		while (this->peek() && this->peek()->kind != SqlTokKind::end)
		{
			std::vector<Cvalue> row = t->blank_row();
			size_t k = 0;
			if (!this->accept_sym("(")) { ++this->errors; return 1; }
			while (this->peek() && !this->is_sym(")"))
			{
				Cvalue v;
				if (0 != this->parse_or(v)) return 1;
				if (cols.empty())
				{
					if (k < row.size()) row[k] = v;
				}
				else if (k < cols.size())
				{
					row[(size_t)cols[k]] = v;
				}
				++k;
				if (!this->accept_sym(",")) break;
			}
			this->expect_sym(")");
			t->rows.push_back(row);
			++inserted;
			if (!this->accept_sym(",")) break;
		}
		*this->out += "sql_inserted=" + std::to_string(inserted) + "\n";
		return this->errors ? 1 : 0;
	}

	int Csql_parser::parse_select()
	{
		std::string name;
		Csql_table *t;
		std::vector<int> cols;
		std::vector<std::string> names;
		std::vector<std::vector<Cvalue> > result;
		bool star = false;
		bool has_where = false;
		size_t where_begin = 0;
		size_t where_end = 0;
		int order_col = -1;
		int order_pos = -1;
		bool order_desc = false;
		long long limit = -1;
		size_t i;
		size_t j;

		if (!this->accept_word("select")) { ++this->errors; return 1; }
		if (this->accept_sym("*")) star = true;
		else
		{
			while (this->peek() && this->peek()->kind != SqlTokKind::end && !this->is_word("from"))
			{
				std::string c = this->parse_column_name();
				if (c.empty()) return 1;
				names.push_back(c);
				if (this->accept_word("as")) this->expect_name();
				if (!this->accept_sym(",")) break;
			}
		}
		if (!this->accept_word("from")) { ++this->errors; return 1; }
		name = this->expect_name();
		t = this->db->find(name);
		if (!t) { ++this->errors; return 1; }
		{
			std::string left_name = name;
			bool left_qualified = false;
			if (this->accept_word("as")) left_name = this->expect_name();
			else if (this->peek() && this->peek()->kind == SqlTokKind::word &&
				!this->is_word("where") && !this->is_word("join") && !this->is_word("inner") &&
				!this->is_word("left") && !this->is_word("order") && !this->is_word("limit"))
				left_name = this->expect_name();
			while (this->is_word("join") || this->is_word("inner") || this->is_word("left"))
			{
				bool keep_left = false;
				std::string right_name;
				std::string right_alias;
				Csql_table *right;
				Csql_table *joined;
				size_t on_begin;
				size_t on_end;
				if (this->accept_word("inner"))
				{
					if (!this->accept_word("join")) { ++this->errors; return 1; }
				}
				else if (this->accept_word("left"))
				{
					this->accept_word("outer");
					keep_left = true;
					if (!this->accept_word("join")) { ++this->errors; return 1; }
				}
				else if (!this->accept_word("join")) break;
				right_name = this->expect_name();
				right = this->db->find(right_name);
				if (!right) { ++this->errors; return 1; }
				right_alias = right_name;
				if (this->accept_word("as")) right_alias = this->expect_name();
				else if (this->peek() && this->peek()->kind == SqlTokKind::word &&
					!this->is_word("on") && !this->is_word("where") && !this->is_word("order") &&
					!this->is_word("limit") && !this->is_word("join") && !this->is_word("inner") &&
					!this->is_word("left")) right_alias = this->expect_name();
				joined = this->make_join_table(t, left_name, left_qualified, right, right_alias);
				this->table = joined;
				this->row = nullptr;
				if (!this->accept_word("on")) { ++this->errors; return 1; }
				on_begin = this->pos;
				{
					Cvalue dummy;
					if (0 != this->parse_or(dummy)) return 1;
				}
				on_end = this->pos;
				if (0 != this->fill_join_table(joined, t, right, on_begin, on_end, keep_left)) return 1;
				t = joined;
				this->table = t;
				left_qualified = true;
			}
		}
		this->table = t;

		if (this->accept_word("where"))
		{
			has_where = true;
			where_begin = this->pos;
			this->row = nullptr;
			{
				Cvalue dummy;
				if (0 != this->parse_or(dummy)) return 1;
			}
			where_end = this->pos;
		}
		if (this->accept_word("order"))
		{
			this->accept_word("by");
			std::string oc = this->parse_column_name();
			order_col = t->index_of(oc);
			if (this->accept_word("desc")) order_desc = true;
		}
		if (this->accept_word("limit"))
		{
			const SqlToken *lt = this->peek();
			if (lt && lt->kind == SqlTokKind::number)
			{
				char *end = nullptr;
				long long v;

				errno = 0;
				v = strtoll(lt->text.c_str(), &end, 10);
				if (end == lt->text.c_str() || *end != '\0' || errno == ERANGE || v < 0)
				{
					++this->errors;
					return 1;
				}
				limit = v;
				++this->pos;
			}
		}

		if (star)
		{
			for (i = 0; i < t->columns.size(); ++i)
			{
				cols.push_back((int)i);
				names.push_back(t->columns[i]);
			}
		}
		else
		{
			for (i = 0; i < names.size(); ++i)
			{
				int idx = t->index_of(names[i]);
				if (idx < 0) { ++this->errors; return 1; }
				cols.push_back(idx);
			}
			for (i = 0; i < names.size(); ++i) names[i] = t->columns[(size_t)cols[i]];
		}
		for (i = 0; i < cols.size(); ++i)
		{
			if (cols[i] == order_col) order_pos = (int)i;
		}
		//ORDER BY a non-selected column: keep it as a hidden trailing field,
		//sort on it, then drop it before emitting rows.
		if (order_col >= 0 && order_pos < 0) order_pos = (int)cols.size();

		for (i = 0; i < t->rows.size(); ++i)
		{
			std::vector<Cvalue> outrow;
			size_t k;
			this->row = &t->rows[i];
			if (has_where)
			{
				Csql_parser sub(this->db, this->out);
				Cvalue w;
				sub.tokens.assign(this->tokens.begin() + (std::ptrdiff_t)where_begin,
					this->tokens.begin() + (std::ptrdiff_t)where_end);
				{
					SqlToken end;
					end.kind = SqlTokKind::end;
					sub.tokens.push_back(end);
				}
				sub.table = t;
				sub.row = &t->rows[i];
				if (0 != sub.parse_or(w)) return 1;
				if (!w.as_bool()) continue;
			}
			for (k = 0; k < cols.size(); ++k) outrow.push_back(t->rows[i][(size_t)cols[k]]);
			if (order_col >= 0 && order_pos == (int)cols.size())
				outrow.push_back(t->rows[i][(size_t)order_col]);
			result.push_back(outrow);
		}

		if (order_pos >= 0)
		{
			for (i = 0; i + 1 < result.size(); ++i)
			{
				for (j = 0; j + 1 < result.size() - i; ++j)
				{
					bool swap = false;
					if (order_desc) swap = result[j][(size_t)order_pos].as_real() < result[j + 1][(size_t)order_pos].as_real();
					else swap = result[j][(size_t)order_pos].as_real() > result[j + 1][(size_t)order_pos].as_real();
					if (swap) std::swap(result[j], result[j + 1]);
				}
			}
		}
		if (order_col >= 0 && order_pos == (int)cols.size())
		{
			for (i = 0; i < result.size(); ++i)
			{
				if ((size_t)order_pos < result[i].size())
					result[i].erase(result[i].begin() + (std::ptrdiff_t)order_pos);
			}
		}
		if (limit >= 0 && (unsigned long long)limit < (unsigned long long)result.size()) result.resize((size_t)limit);

		*this->out += "sql_columns=";
		for (i = 0; i < names.size(); ++i)
		{
			if (i) *this->out += "|";
			*this->out += names[i];
		}
		*this->out += "\n";
		for (i = 0; i < result.size(); ++i) this->emit_row(result[i]);
		*this->out += "sql_rows=" + std::to_string((long long)result.size()) + "\n";
		return this->errors ? 1 : 0;
	}

		int Csql_parser::eval_range(size_t begin, size_t end, Cvalue &out)
	{
		Csql_parser sub(this->db, this->out);
		SqlToken tail;
		sub.tokens.assign(this->tokens.begin() + (std::ptrdiff_t)begin,
			this->tokens.begin() + (std::ptrdiff_t)end);
		tail.kind = SqlTokKind::end;
		sub.tokens.push_back(tail);
		sub.table = this->table;
		sub.row = this->row;
		return sub.parse_or(out);
	}

	Csql_table *Csql_parser::make_join_table(Csql_table *left, const std::string &left_name,
		bool left_qualified, Csql_table *right, const std::string &right_name)
	{
		Csql_table *joined = this->db->add_view(new Csql_table());
		size_t i;
		joined->name = left_name + "_" + right_name;
		for (i = 0; i < left->columns.size(); ++i)
		{
			joined->columns.push_back(left_qualified ? left->columns[i] : left_name + "." + left->columns[i]);
			joined->types.push_back(left->types[i]);
		}
		for (i = 0; i < right->columns.size(); ++i)
		{
			joined->columns.push_back(right_name + "." + right->columns[i]);
			joined->types.push_back(right->types[i]);
		}
		return joined;
	}

	int Csql_parser::fill_join_table(Csql_table *joined, Csql_table *left, Csql_table *right,
		size_t on_begin, size_t on_end, bool keep_left)
	{
		Csql_parser sub(this->db, this->out);
		SqlToken tail;
		size_t i;
		size_t j;
		std::vector<bool> matched;
		sub.tokens.assign(this->tokens.begin() + (std::ptrdiff_t)on_begin,
			this->tokens.begin() + (std::ptrdiff_t)on_end);
		tail.kind = SqlTokKind::end;
		sub.tokens.push_back(tail);
		sub.table = joined;
		matched.assign(left->rows.size(), false);
		for (i = 0; i < left->rows.size(); ++i)
		{
			for (j = 0; j < right->rows.size(); ++j)
			{
				std::vector<Cvalue> row = left->rows[i];
				Cvalue w;
				row.insert(row.end(), right->rows[j].begin(), right->rows[j].end());
				sub.row = &row;
				sub.pos = 0;
				if (0 != sub.parse_or(w)) return 1;
				if (w.as_bool())
				{
					joined->rows.push_back(row);
					matched[i] = true;
				}
			}
		}
		if (keep_left)
		{
			size_t nulls = joined->columns.size() - left->columns.size();
			for (i = 0; i < left->rows.size(); ++i)
			{
				if (matched[i]) continue;
				std::vector<Cvalue> row = left->rows[i];
				for (j = 0; j < nulls; ++j) row.push_back(Cvalue::make_none());
				joined->rows.push_back(row);
			}
		}
		return 0;
	}

	int Csql_parser::parse_update()
	{
		struct Assignment
		{
			int col;
			size_t begin;
			size_t end;
		};
		std::string name;
		Csql_table *t;
		std::vector<Assignment> assignments;
		bool has_where = false;
		size_t where_begin = 0;
		size_t where_end = 0;
		int updated = 0;
		size_t i;
		size_t j;

		if (!this->accept_word("update")) { ++this->errors; return 1; }
		name = this->expect_name();
		t = this->db->find(name);
		if (!t) { ++this->errors; return 1; }
		this->table = t;
		if (!this->accept_word("set")) { ++this->errors; return 1; }
		while (this->peek() && this->peek()->kind != SqlTokKind::end && !this->is_word("where"))
		{
			Assignment a;
			std::string col = this->expect_name();
			a.col = t->index_of(col);
			if (a.col < 0) { ++this->errors; return 1; }
			if (!this->accept_sym("=")) { ++this->errors; return 1; }
			a.begin = this->pos;
			this->row = nullptr;
			{
				Cvalue dummy;
				if (0 != this->parse_or(dummy)) return 1;
			}
			a.end = this->pos;
			assignments.push_back(a);
			if (!this->accept_sym(",")) break;
		}
		if (this->accept_word("where"))
		{
			has_where = true;
			where_begin = this->pos;
			this->row = nullptr;
			{
				Cvalue dummy;
				if (0 != this->parse_or(dummy)) return 1;
			}
			where_end = this->pos;
		}
		for (i = 0; i < t->rows.size(); ++i)
		{
			std::vector<Cvalue> &row = t->rows[i];
			this->row = &row;
			if (has_where)
			{
				Cvalue w;
				if (0 != this->eval_range(where_begin, where_end, w)) return 1;
				if (!w.as_bool()) continue;
			}
			for (j = 0; j < assignments.size(); ++j)
			{
				Cvalue v;
				if (0 != this->eval_range(assignments[j].begin, assignments[j].end, v)) return 1;
				row[(size_t)assignments[j].col] = v;
			}
			++updated;
		}
		*this->out += "sql_updated=" + std::to_string(updated) + "\n";
		return this->errors ? 1 : 0;
	}

	int Csql_parser::parse_delete()
	{
		std::string name;
		Csql_table *t;
		bool has_where = false;
		size_t where_begin = 0;
		size_t where_end = 0;
		std::vector<std::vector<Cvalue> > kept;
		size_t i;
		int deleted;

		if (!this->accept_word("delete")) { ++this->errors; return 1; }
		if (!this->accept_word("from")) { ++this->errors; return 1; }
		name = this->expect_name();
		t = this->db->find(name);
		if (!t) { ++this->errors; return 1; }
		this->table = t;
		if (this->accept_word("where"))
		{
			has_where = true;
			where_begin = this->pos;
			this->row = nullptr;
			{
				Cvalue dummy;
				if (0 != this->parse_or(dummy)) return 1;
			}
			where_end = this->pos;
		}
		for (i = 0; i < t->rows.size(); ++i)
		{
			bool match = true;
			this->row = &t->rows[i];
			if (has_where)
			{
				Cvalue w;
				if (0 != this->eval_range(where_begin, where_end, w)) return 1;
				match = w.as_bool();
			}
			if (!match) kept.push_back(t->rows[i]);
		}
		deleted = (int)(t->rows.size() - kept.size());
		t->rows = kept;
		*this->out += "sql_deleted=" + std::to_string(deleted) + "\n";
		return this->errors ? 1 : 0;
	}

	int Csql_parser::parse_statement()
	{
		if (this->is_word("create")) return this->parse_create();
		if (this->is_word("insert")) return this->parse_insert();
		if (this->is_word("select")) return this->parse_select();
		if (this->is_word("update")) return this->parse_update();
		if (this->is_word("delete")) return this->parse_delete();
		if (this->accept_word("begin"))
		{
			this->accept_word("transaction");
			this->accept_word("work");
			if (0 != this->db->begin()) { ++this->errors; return 1; }
			*this->out += "sql_begin=t\n";
			return 0;
		}
		if (this->accept_word("commit"))
		{
			this->accept_word("transaction");
			this->accept_word("work");
			if (0 != this->db->commit()) { ++this->errors; return 1; }
			*this->out += "sql_commit=t\n";
			return 0;
		}
		if (this->accept_word("rollback"))
		{
			this->accept_word("transaction");
			this->accept_word("work");
			if (0 != this->db->rollback()) { ++this->errors; return 1; }
			*this->out += "sql_rollback=t\n";
			return 0;
		}
		++this->errors;
		return 1;
	}

	//-------------- public class --------------

	Ckeyword_sql::Ckeyword_sql()
	{
		this->my_init();
	}

	Ckeyword_sql::~Ckeyword_sql()
	{
	}

	int Ckeyword_sql::my_init(void *p)
	{
		this->name = "Ckeyword_sql";
		this->alias = "keyword_sql";
		return 0;
	}

	static int split_statements(const std::string &src, std::vector<std::string> &out)
	{
		size_t i = 0;
		size_t start = 0;
		bool in_quote = false;
		char quote = 0;
		while (i <= src.size())
		{
			char c = (i < src.size()) ? src[i] : ';';
			if (in_quote)
			{
				if (c == quote)
				{
					if (i + 1 < src.size() && src[i + 1] == quote) { i += 2; continue; }
					in_quote = false;
				}
			}
			else if (c == '\'' || c == '"')
			{
				in_quote = true;
				quote = c;
			}
			else if (c == ';' || i == src.size())
			{
				std::string stmt = src.substr(start, i - start);
				size_t a = stmt.find_first_not_of(" \t\r\n");
				if (a != std::string::npos)
				{
					size_t b = stmt.find_last_not_of(" \t\r\n");
					out.push_back(stmt.substr(a, b - a + 1));
				}
				start = i + 1;
			}
			++i;
		}
		return 0;
	}

	int Ckeyword_sql::run(const std::string &sql, std::string &out)
	{
		std::vector<std::string> stmts;
		Csql_db db;
		size_t i;

		split_statements(sql, stmts);
		for (i = 0; i < stmts.size(); ++i)
		{
			Csql_parser p(&db, &out);
			tokenize(stmts[i], p.tokens);
			if (0 != p.parse_statement() || p.errors > 0)
			{
				out += "sql_error=statement_failed stmt=" + stmts[i] +
					" errors=" + std::to_string(p.errors) + "\n";
				return 1;
			}
		}
		return 0;
	}

	int Ckeyword_sql::run_file(const char *path, std::string &out)
	{
		std::ifstream in(path, std::ios::binary);
		std::string sql;
		if (!in.is_open())
		{
			out += "sql_error=open_failed\n";
			return 1;
		}
		std::ostringstream ss;
		ss << in.rdbuf();
		sql = ss.str();
		return this->run(sql, out);
	}

	//#define KEYWORD_SQL_TEST 0//1
#if KEYWORD_SQL_TEST
int main()
{
	Ckeyword_sql sql;
	std::string out;
	return sql.run("create table t(a int); insert into t values(1);", out) == 0 ? 0 : 1;
}
#endif
}
