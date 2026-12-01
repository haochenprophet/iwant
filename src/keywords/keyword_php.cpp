#include "keyword_php.h"

#include <string>
#include <vector>

namespace n_keyword {

	struct PhpAltFrame
	{
		std::string end_word;
		int closes;
	};

	static bool php_word(const CodeToken &t, const char *w)
	{
		return (t.kind == code_keyword || t.kind == code_identifier) && t.text == w;
	}

	static bool php_punct(const CodeToken &t, const char *p)
	{
		return t.kind == code_punct && t.text == p;
	}

	static CodeToken php_brace(const CodeToken &at, const char *text)
	{
		CodeToken t;
		t.kind = code_punct;
		t.text = text;
		t.line = at.line;
		t.col = at.col;
		return t;
	}

	static CodeToken php_word_token(const CodeToken &at, const char *text)
	{
		CodeToken t;
		t.kind = code_keyword;
		t.text = text;
		t.line = at.line;
		t.col = at.col;
		return t;
	}

	int php_expand_alt(std::vector<CodeToken> &tokens)
	{
		std::vector<CodeToken> out;
		std::vector<PhpAltFrame> stack;
		size_t i;

		for (i = 0; i < tokens.size(); ++i)
		{
			CodeToken t = tokens[i];
			const char *end_word = nullptr;
			bool opener = false;

			if (php_word(t, "if")) { opener = true; end_word = "endif"; }
			else if (php_word(t, "foreach")) { opener = true; end_word = "endforeach"; }
			else if (php_word(t, "for")) { opener = true; end_word = "endfor"; }
			else if (php_word(t, "while")) { opener = true; end_word = "endwhile"; }
			else if (php_word(t, "switch")) { opener = true; end_word = "endswitch"; }
			else if (php_word(t, "declare")) { opener = true; end_word = "enddeclare"; }

			if (opener)
			{
				size_t j = i + 1;
				int depth = 0;
				bool colon = false;
				while (j < tokens.size())
				{
					const CodeToken &p = tokens[j];
					if (php_punct(p, "(")) ++depth;
					else if (php_punct(p, ")")) --depth;
					else if (depth == 0 && php_punct(p, ":")) { colon = true; break; }
					else if (depth == 0 && (php_punct(p, "{") || php_punct(p, ";"))) break;
					++j;
				}
				if (colon)
				{
					PhpAltFrame frame;
					frame.end_word = end_word;
					frame.closes = 1;
					if (php_word(t, "declare"))
					{
						out.push_back(php_brace(t, "{"));
					}
					else
					{
						out.push_back(t);
						out.insert(out.end(), tokens.begin() + (std::ptrdiff_t)(i + 1),
							tokens.begin() + (std::ptrdiff_t)j);
						out.push_back(php_brace(tokens[j], "{"));
					}
					stack.push_back(frame);
					i = j;
					continue;
				}
			}

			if (php_word(t, "elseif") && !stack.empty() && stack.back().end_word == "endif")
			{
				size_t j = i + 1;
				int depth = 0;
				while (j < tokens.size())
				{
					const CodeToken &p = tokens[j];
					if (php_punct(p, "(")) ++depth;
					else if (php_punct(p, ")")) --depth;
					else if (depth == 0 && php_punct(p, ":")) break;
					++j;
				}
				if (j < tokens.size())
				{
					out.push_back(php_brace(t, "}"));
					out.push_back(php_word_token(t, "else"));
					out.push_back(php_word_token(t, "if"));
					out.insert(out.end(), tokens.begin() + (std::ptrdiff_t)(i + 1),
						tokens.begin() + (std::ptrdiff_t)j);
					out.push_back(php_brace(tokens[j], "{"));
					stack.back().closes += 1;
					i = j;
					continue;
				}
			}
			if (php_word(t, "else") && !stack.empty() && stack.back().end_word == "endif")
			{
				size_t j = i + 1;
				while (j < tokens.size())
				{
					const CodeToken &p = tokens[j];
					if (php_punct(p, ":")) break;
					++j;
				}
				if (j < tokens.size())
				{
					out.push_back(php_brace(t, "}"));
					out.push_back(t);
					out.push_back(php_brace(tokens[j], "{"));
					i = j;
					continue;
				}
			}

			if (!stack.empty() && php_word(t, stack.back().end_word.c_str()))
			{
				int k;
				for (k = 0; k < stack.back().closes; ++k) out.push_back(php_brace(t, "}"));
				stack.pop_back();
				if (i + 1 < tokens.size() && php_punct(tokens[i + 1], ";")) ++i;
				continue;
			}

			out.push_back(t);
		}
		tokens = out;
		return 0;
	}
}
