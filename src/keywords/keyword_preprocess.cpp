#include "keyword_preprocess.h"

#include <map>
#include <string>
#include <vector>

namespace n_keyword {

	struct PreprocessFrame
	{
		bool parent_active;
		bool active;
		bool else_seen;
	};

	static bool pp_word(const CodeToken &t, const char *w)
	{
		return (t.kind == code_keyword || t.kind == code_identifier) && t.text == w;
	}

	static bool pp_punct(const CodeToken &t, const char *p)
	{
		return t.kind == code_punct && t.text == p;
	}

	static bool pp_value(const std::string &v)
	{
		if (v.empty()) return true;
		if (v == "0") return false;
		if (v == "false") return false;
		return true;
	}

	static size_t pp_line_end(const std::vector<CodeToken> &tokens, size_t start, int line)
	{
		size_t i = start;
		while (i < tokens.size() && tokens[i].line == line) ++i;
		return i;
	}

	static bool pp_condition(const std::vector<CodeToken> &tokens, size_t begin, size_t end,
		const std::map<std::string, std::string> &defines)
	{
		size_t i = begin;
		bool negate = false;
		while (i < end && pp_punct(tokens[i], "!")) { negate = !negate; ++i; }
		if (i >= end) return true;
		if (tokens[i].kind == code_number)
		{
			bool v = pp_value(tokens[i].text);
			return negate ? !v : v;
		}
		if (pp_word(tokens[i], "defined"))
		{
			++i;
			if (i < end && pp_punct(tokens[i], "(")) ++i;
			if (i < end)
			{
				bool v = defines.find(tokens[i].text) != defines.end();
				return negate ? !v : v;
			}
			return negate;
		}
		if (tokens[i].kind == code_identifier || tokens[i].kind == code_keyword)
		{
			std::map<std::string, std::string>::const_iterator it = defines.find(tokens[i].text);
			bool v = (it == defines.end()) ? true : pp_value(it->second);
			return negate ? !v : v;
		}
		return !negate;
	}

	int preprocess_conditions(std::vector<CodeToken> &tokens)
	{
		std::vector<CodeToken> out;
		std::vector<PreprocessFrame> stack;
		std::map<std::string, std::string> defines;
		bool active = true;
		size_t i = 0;

		while (i < tokens.size())
		{
			const CodeToken &t = tokens[i];
			if (!pp_punct(t, "#"))
			{
				if (active) out.push_back(t);
				++i;
				continue;
			}
			if (i + 1 >= tokens.size())
			{
				++i;
				continue;
			}
			const CodeToken &d = tokens[i + 1];
			size_t end = pp_line_end(tokens, i + 1, t.line);
			std::string directive = d.text;

			if (directive == "define")
			{
				if (active && i + 2 < end)
				{
					std::string name = tokens[i + 2].text;
					std::string value;
					size_t k;
					for (k = i + 3; k < end; ++k)
					{
						if (!value.empty()) value += " ";
						value += tokens[k].text;
					}
					defines[name] = value;
				}
				i = end;
				continue;
			}
			if (directive == "undef")
			{
				if (active && i + 2 < end) defines.erase(tokens[i + 2].text);
				i = end;
				continue;
			}
			if (directive == "if" || directive == "ifdef" || directive == "ifndef")
			{
				bool cond = true;
				if (directive == "if") cond = pp_condition(tokens, i + 2, end, defines);
				else if (i + 2 < end)
				{
					bool defined = defines.find(tokens[i + 2].text) != defines.end();
					cond = (directive == "ifdef") ? defined : !defined;
				}
				PreprocessFrame frame;
				frame.parent_active = active;
				frame.active = active && cond;
				frame.else_seen = false;
				stack.push_back(frame);
				active = frame.active;
				i = end;
				continue;
			}
			if (directive == "elif")
			{
				if (!stack.empty())
				{
					PreprocessFrame &frame = stack.back();
					if (frame.parent_active && !frame.else_seen)
					{
						bool cond = pp_condition(tokens, i + 2, end, defines);
						frame.active = cond;
						active = cond;
					}
					else
					{
						frame.active = false;
						active = false;
					}
				}
				i = end;
				continue;
			}
			if (directive == "else")
			{
				if (!stack.empty())
				{
					PreprocessFrame &frame = stack.back();
					frame.else_seen = true;
					frame.active = frame.parent_active && !frame.active;
					active = frame.active;
				}
				i = end;
				continue;
			}
			if (directive == "endif")
			{
				if (!stack.empty()) stack.pop_back();
				active = stack.empty() ? true : stack.back().active;
				i = end;
				continue;
			}
			//include and any unknown directive are ignored for now
			i = end;
		}
		tokens = out;
		return 0;
	}
}
