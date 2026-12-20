#ifndef OBJECT_JSON_H
#define OBJECT_JSON_H

#include <string>
#include <list>
#include <vector>
#include <utility>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>

/*
 Round 010/011: minimal JSON writer + parser (no third-party dependency).
 Pure functions: compile and run without the object world or a database.
 Scope: string escaping, numbers, booleans, null, flat/nested arrays and objects.
 Used by the payload column (Round 009) and by the future loader (G11).
*/

namespace n_object_json {

	// ---------------------------------------------------------------- writer

	inline std::string json_escape(const std::string &s)
	{
		std::string o;
		for (size_t i = 0; i < s.size(); ++i)
		{
			unsigned char c = (unsigned char)s[i];
			if (c == '"') o += "\\\"";
			else if (c == '\\') o += "\\\\";
			else if (c == '\n') o += "\\n";
			else if (c == '\r') o += "\\r";
			else if (c == '\t') o += "\\t";
			else if (c < 0x20)
			{
				char buf[8];
				snprintf(buf, sizeof(buf), "\\u%04X", (unsigned int)c);
				o += buf;
			}
			else o += (char)c;
		}
		return o;
	}

	inline std::string json_quote(const std::string &s)
	{
		return std::string("\"") + json_escape(s) + "\"";
	}

	inline std::string json_number(long long v)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%lld", v);
		return std::string(buf);
	}

	inline std::string json_double(double v)
	{
		char buf[64];
		snprintf(buf, sizeof(buf), "%.17g", v);
		return std::string(buf);
	}

	inline std::string json_bool(bool v)
	{
		return v ? "true" : "false";
	}

	inline std::string json_kv(const char *key, const std::string &value_json)
	{
		return json_quote(key != nullptr ? key : "") + ":" + value_json;
	}

	inline std::string json_join(const std::list<std::string> &items, const char *open, const char *close)
	{
		std::string o = open;
		bool first = true;
		for (std::list<std::string>::const_iterator it = items.begin(); it != items.end(); ++it)
		{
			if (!first) o += ",";
			o += *it;
			first = false;
		}
		o += close;
		return o;
	}

	inline std::string json_object(const std::list<std::string> &kvs)
	{
		return json_join(kvs, "{", "}");
	}

	inline std::string json_array(const std::list<std::string> &items)
	{
		return json_join(items, "[", "]");
	}

	// ---------------------------------------------------------------- value tree

	enum class JsonType { null_, bool_, number_, string_, array_, object_ };

	struct JsonValue
	{
		JsonType type;
		bool b;
		double num;
		bool is_uint;
		unsigned long long u;
		std::string str;
		std::vector<JsonValue> arr;
		std::vector<std::pair<std::string, JsonValue> > obj;
		JsonValue() : type(JsonType::null_), b(false), num(0.0), is_uint(false), u(0) {}
	};

	inline void json_utf8_append(std::string &o, unsigned int cp)
	{
		if (cp <= 0x7F) o += (char)cp;
		else if (cp <= 0x7FF)
		{
			o += (char)(0xC0 | (cp >> 6));
			o += (char)(0x80 | (cp & 0x3F));
		}
		else if (cp <= 0xFFFF)
		{
			o += (char)(0xE0 | (cp >> 12));
			o += (char)(0x80 | ((cp >> 6) & 0x3F));
			o += (char)(0x80 | (cp & 0x3F));
		}
		else
		{
			o += (char)(0xF0 | (cp >> 18));
			o += (char)(0x80 | ((cp >> 12) & 0x3F));
			o += (char)(0x80 | ((cp >> 6) & 0x3F));
			o += (char)(0x80 | (cp & 0x3F));
		}
	}

	class JsonParser
	{
	public:
		JsonParser(const std::string &s) : s_(s), i_(0) {}

		bool parse(JsonValue &v)
		{
			skip();
			if (!value(v)) return false;
			skip();
			return i_ == s_.size();
		}
	private:
		const std::string &s_;
		size_t i_;

		void skip()
		{
			while (i_ < s_.size())
			{
				char c = s_[i_];
				if (c == ' ' || c == '\t' || c == '\n' || c == '\r') i_++;
				else break;
			}
		}

		bool hex4(unsigned int &out)
		{
			if (i_ + 4 > s_.size()) return false;
			out = 0;
			for (int k = 0; k < 4; k++)
			{
				char c = s_[i_ + k];
				unsigned int d;
				if (c >= '0' && c <= '9') d = (unsigned int)(c - '0');
				else if (c >= 'a' && c <= 'f') d = (unsigned int)(c - 'a' + 10);
				else if (c >= 'A' && c <= 'F') d = (unsigned int)(c - 'A' + 10);
				else return false;
				out = (out << 4) | d;
			}
			i_ += 4;
			return true;
		}

		bool string_(std::string &out)
		{
			if (i_ >= s_.size() || s_[i_] != '"') return false;
			i_++;
			out.clear();
			while (i_ < s_.size())
			{
				char c = s_[i_++];
				if (c == '"') return true;
				if (c != '\\') { out += c; continue; }
				if (i_ >= s_.size()) return false;
				char e = s_[i_++];
				if (e == '"') out += '"';
				else if (e == '\\') out += '\\';
				else if (e == '/') out += '/';
				else if (e == 'b') out += '\b';
				else if (e == 'f') out += '\f';
				else if (e == 'n') out += '\n';
				else if (e == 'r') out += '\r';
				else if (e == 't') out += '\t';
				else if (e == 'u')
				{
					unsigned int cp = 0;
					if (!hex4(cp)) return false;
					if (cp >= 0xD800 && cp <= 0xDBFF)
					{
						unsigned int low = 0;
						if (i_ + 1 < s_.size() && s_[i_] == '\\' && s_[i_ + 1] == 'u')
						{
							i_ += 2;
							if (!hex4(low)) return false;
							if (low >= 0xDC00 && low <= 0xDFFF)
								cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
							else return false;
						}
						else return false;
					}
					json_utf8_append(out, cp);
				}
				else return false;
			}
			return false;
		}

		bool number_(JsonValue &v)
		{
			const char *p = s_.c_str() + i_;
			char *end = nullptr;
			double d = strtod(p, &end);

			if (end == p) return false;
			i_ += (size_t)(end - p);
			v.type = JsonType::number_;
			v.num = d;
			//Preserve exact 64-bit unsigned integers (ACTION_T masks) instead of
			//round-tripping them through double (which loses bits above 2^53).
			if (*p >= '0' && *p <= '9')
			{
				bool plain = true;
				for (const char *t = p; t < end; ++t)
				{
					if (*t == '.' || *t == 'e' || *t == 'E' || *t == '+') { plain = false; break; }
				}
				if (plain)
				{
					char *uend = nullptr;
					unsigned long long u;
					errno = 0;
					u = strtoull(p, &uend, 10);
					if (uend == end && errno != ERANGE)
					{
						v.is_uint = true;
						v.u = u;
					}
				}
			}
			return true;
		}

		bool object_(JsonValue &v)
		{
			if (s_[i_] != '{') return false;
			i_++;
			v.type = JsonType::object_;
			skip();
			if (i_ < s_.size() && s_[i_] == '}') { i_++; return true; }
			while (true)
			{
				skip();
				std::string key;
				if (!string_(key)) return false;
				skip();
				if (i_ >= s_.size() || s_[i_] != ':') return false;
				i_++;
				JsonValue item;
				if (!value(item)) return false;
				v.obj.push_back(std::make_pair(key, item));
				skip();
				if (i_ >= s_.size()) return false;
				if (s_[i_] == ',') { i_++; continue; }
				if (s_[i_] == '}') { i_++; return true; }
				return false;
			}
		}

		bool array_(JsonValue &v)
		{
			if (s_[i_] != '[') return false;
			i_++;
			v.type = JsonType::array_;
			skip();
			if (i_ < s_.size() && s_[i_] == ']') { i_++; return true; }
			while (true)
			{
				JsonValue item;
				if (!value(item)) return false;
				v.arr.push_back(item);
				skip();
				if (i_ >= s_.size()) return false;
				if (s_[i_] == ',') { i_++; continue; }
				if (s_[i_] == ']') { i_++; return true; }
				return false;
			}
		}

		bool value(JsonValue &v)
		{
			skip();
			if (i_ >= s_.size()) return false;
			char c = s_[i_];
			if (c == '{') return object_(v);
			if (c == '[') return array_(v);
			if (c == '"')
			{
				v.type = JsonType::string_;
				return string_(v.str);
			}
			if (s_.compare(i_, 4, "true") == 0) { i_ += 4; v.type = JsonType::bool_; v.b = true; return true; }
			if (s_.compare(i_, 5, "false") == 0) { i_ += 5; v.type = JsonType::bool_; v.b = false; return true; }
			if (s_.compare(i_, 4, "null") == 0) { i_ += 4; v.type = JsonType::null_; return true; }
			return number_(v);
		}
	};

	inline const JsonValue *json_member(const JsonValue &o, const char *key)
	{
		if (o.type != JsonType::object_ || key == nullptr) return nullptr;
		for (size_t i = 0; i < o.obj.size(); ++i)
		{
			if (o.obj[i].first == key) return &o.obj[i].second;
		}
		return nullptr;
	}

	inline bool json_parse(const std::string &text, JsonValue &out)
	{
		JsonParser p(text);
		return p.parse(out);
	}

	// ---------------------------------------------------------------- dump

	inline std::string json_dump(const JsonValue &v)
	{
		if (v.type == JsonType::null_) return "null";
		if (v.type == JsonType::bool_) return json_bool(v.b);
		if (v.type == JsonType::string_) return json_quote(v.str);
		if (v.type == JsonType::number_)
		{
			if (v.is_uint)
			{
				char buf[32];
				snprintf(buf, sizeof(buf), "%llu", v.u);
				return std::string(buf);
			}
			if (v.num == (double)(long long)v.num && v.num < 1e15 && v.num > -1e15)
			{
				char buf[32];
				snprintf(buf, sizeof(buf), "%lld", (long long)v.num);
				return std::string(buf);
			}
			return json_double(v.num);
		}
		if (v.type == JsonType::array_)
		{
			std::list<std::string> items;
			for (size_t i = 0; i < v.arr.size(); ++i) items.push_back(json_dump(v.arr[i]));
			return json_array(items);
		}
		std::list<std::string> kvs;
		for (size_t i = 0; i < v.obj.size(); ++i)
			kvs.push_back(json_kv(v.obj[i].first.c_str(), json_dump(v.obj[i].second)));
		return json_object(kvs);
	}

}//namespace n_object_json

#endif
