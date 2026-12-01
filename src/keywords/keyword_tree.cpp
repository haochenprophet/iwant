#include "keyword_tree.h"

#include "keywords_factory.inc"

#include <string.h>

#include <string>
#include <vector>

namespace n_keyword {

	static std::vector<std::string> split_value(const char *text)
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

	Ckeyword_tree::Ckeyword_tree()
	{
		this->root = nullptr;
		this->nodes = 0;
		this->keywords = 0;
		this->errors = 0;
		this->my_init();
	}

	Ckeyword_tree::~Ckeyword_tree()
	{
		if (this->root)
		{
			delete this->root;
			this->root = nullptr;
		}
	}

	int Ckeyword_tree::my_init(void *p)
	{
		this->name = "Ckeyword_tree";
		this->alias = "tree";
		return 0;
	}

	int Ckeyword_tree::build(CodeNode &src, const char *language)
	{
		if (language) this->language = language;
		return this->build(src);
	}

	int Ckeyword_tree::build(CodeNode &src)
	{
		if (this->root)
		{
			delete this->root;
			this->root = nullptr;
		}
		this->nodes = 0;
		this->keywords = 0;
		this->errors = 0;
		this->root = this->build_node(src);
		return this->nodes;
	}

	Ckeyword_node *Ckeyword_tree::build_node(CodeNode &src)
	{
		Ckeyword_node *n = new Ckeyword_node();
		size_t i;

		n->kind = src.kind;
		n->value = src.value;
		n->line = src.line;
		n->col = src.col;
		++this->nodes;
		for (i = 0; i < src.kids.size(); ++i)
		{
			n->add(this->build_node(src.kids[i]));
		}
		this->bind(n, src);
		return n;
	}

	void Ckeyword_tree::bind(Ckeyword_node *node, CodeNode &src)
	{
		std::string word = this->keyword_word(src);
		if (word.empty()) return;
		node->keyword = this->make_keyword(word.c_str());
		if (node->keyword) ++this->keywords;
	}

	std::string Ckeyword_tree::keyword_word(CodeNode &src)
	{
		const std::string &k = src.kind;

		if (k == "If") return "if";
		if (k == "While") return "while";
		if (k == "For" || k == "ForIn") return "for";
		if (k == "DoWhile") return "do";
		if (k == "Switch") return "switch";
		if (k == "Case") return "case";
		if (k == "Default") return "default";
		if (k == "Break") return "break";
		if (k == "Continue") return "continue";
		if (k == "Return") return "return";
		if (k == "Pass") return "pass";
		if (k == "Try") return "try";
		if (k == "Throw") return "throw";
		if (k == "Assert") return "assert";
		if (k == "With") return "with";
		if (k == "ForEach") return "foreach";
		if (k == "Goto") return "goto";
		if (k == "New") return "new";
		if (k == "Delete") return "delete";
		if (k == "ClassDecl") return "class";
		if (k == "EnumDecl") return "enum";
		if (k == "TypedefDecl") return "typedef";
		if (k == "FunctionDecl")
		{
			if (src.value.size() > 4 && 0 == src.value.compare(0, 4, "def ")) return "def";
			{
				std::vector<std::string> w = split_value(src.value.c_str());
				size_t i;
				for (i = 0; i < w.size(); ++i)
				{
					if (keyword_kind_of(w[i].c_str()) == KeywordKind::type_) return w[i];
				}
			}
			return "int";
		}
		if (k == "VarDecl")
		{
			std::vector<std::string> w = split_value(src.value.c_str());
			size_t i;
			for (i = 0; i < w.size(); ++i)
			{
				if (keyword_kind_of(w[i].c_str()) == KeywordKind::type_) return w[i];
			}
			return "int";
		}
		return "";
	}

	n_keyword::Ckeyword *Ckeyword_tree::make_keyword(const char *word)
	{
		n_keyword::Ckeyword *k;

		if (!word) return nullptr;
		k = make_keyword_all(word);
		if (k) return k;
		k = new Ckeyword();
		k->set_word(word);
		return k;
	}
}

//#define KEYWORD_TREE_TEST 0//1
#if KEYWORD_TREE_TEST
int main()
{
	//Ckeyword_tree requires CcodeParser input; see ai/interpret/validation
	return 0;
}
#endif
