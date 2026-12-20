#include "http_message.h"
#include "http_def.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace n_http {

	ChttpMessage::ChttpMessage()
	{
		this->my_init();
	}

	int ChttpMessage::my_init(void *p)
	{
		this->name = "ChttpMessage";
		this->alias = "http_message";
		this->type = (int)HttpMessageType::none;
		this->status = 0;
		this->chunked = false;
		return 0;
	}

	size_t ChttpMessage::my_size()
	{
		return sizeof(ChttpMessage);
	}

	void ChttpMessage::clear_all()
	{
		this->type = (int)HttpMessageType::none;
		this->method.clear();
		this->target.clear();
		this->version.clear();
		this->status = 0;
		this->reason.clear();
		this->headers.clear();
		this->body.clear();
		this->chunked = false;
	}

	string ChttpMessage::lower(const string &s)
	{
		string out(s);
		size_t i;

		for (i = 0; i < out.size(); i++)
		{
			if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
		}
		return out;
	}

	string ChttpMessage::trim_ows(const string &s)
	{
		size_t b = 0;
		size_t e = s.size();

		while (b < e && (s[b] == ' ' || s[b] == '\t')) b++;
		while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) e--;
		return s.substr(b, e - b);
	}

	bool ChttpMessage::is_token(const string &s)
	{
		static const char *extra = "!#$%&'*+-.^_`|~";
		size_t i;

		if (s.empty()) return false;
		for (i = 0; i < s.size(); i++)
		{
			unsigned char c = (unsigned char)s[i];
			if (!(isalnum(c) || strchr(extra, (int)c))) return false;
		}
		return true;
	}

	bool ChttpMessage::valid_header_name(const string &name)
	{
		return is_token(name);
	}

	bool ChttpMessage::valid_header_value(const string &value)
	{
		size_t i;

		for (i = 0; i < value.size(); i++)
		{
			unsigned char c = (unsigned char)value[i];
			if (c == '\r' || c == '\n' || c == 0 || (c < 0x20 && c != '\t') || c == 0x7F)
			{
				return false;
			}
		}
		return true;
	}

	int ChttpMessage::add_header(const string &name, const string &value)
	{
		if (!valid_header_name(name) || !valid_header_value(value)) return -1;
		this->headers.push_back(std::make_pair(name, trim_ows(value)));
		return 0;
	}

	int ChttpMessage::set_header(const string &name, const string &value)
	{
		this->remove_header(name);
		return this->add_header(name, value);
	}

	bool ChttpMessage::has_header(const string &name) const
	{
		string want = lower(name);
		size_t i;

		for (i = 0; i < this->headers.size(); i++)
		{
			if (lower(this->headers[i].first) == want) return true;
		}
		return false;
	}

	string ChttpMessage::header(const string &name) const
	{
		string want = lower(name);
		size_t i;

		for (i = 0; i < this->headers.size(); i++)
		{
			if (lower(this->headers[i].first) == want) return this->headers[i].second;
		}
		return string();
	}

	std::vector<string> ChttpMessage::header_values(const string &name) const
	{
		std::vector<string> out;
		string want = lower(name);
		size_t i;

		for (i = 0; i < this->headers.size(); i++)
		{
			if (lower(this->headers[i].first) == want) out.push_back(this->headers[i].second);
		}
		return out;
	}

	int ChttpMessage::remove_header(const string &name)
	{
		string want = lower(name);
		std::vector<std::pair<string, string> > kept;
		size_t i;
		int removed = 0;

		for (i = 0; i < this->headers.size(); i++)
		{
			if (lower(this->headers[i].first) == want) removed++;
			else kept.push_back(this->headers[i]);
		}
		this->headers.swap(kept);
		return removed;
	}

	bool ChttpMessage::is_chunked() const
	{
		std::vector<string> values = this->header_values("Transfer-Encoding");
		size_t i;

		for (i = 0; i < values.size(); i++)
		{
			std::vector<string> parts;
			size_t start = 0;
			string v = lower(values[i]);
			while (start <= v.size())
			{
				size_t comma = v.find(',', start);
				string item = trim_ows(comma == string::npos ? v.substr(start) : v.substr(start, comma - start));
				if (!item.empty()) parts.push_back(item);
				if (comma == string::npos) break;
				start = comma + 1;
			}
			if (!parts.empty() && parts[parts.size() - 1] == "chunked") return true;
		}
		return false;
	}

	bool ChttpMessage::connection_close() const
	{
		string v = lower(this->header("Connection"));
		if (v.find("close") != string::npos) return true;
		if (this->version == "HTTP/1.0" && v.find("keep-alive") == string::npos) return true;
		return false;
	}

	int ChttpMessage::content_length(long long *out) const
	{
		std::vector<string> values = this->header_values("Content-Length");
		long long result = -1;
		size_t i;

		if (out) *out = 0;
		if (values.empty()) return 0;
		for (i = 0; i < values.size(); i++)
		{
			string v = trim_ows(values[i]);
			char *end = nullptr;
			long long n;

			if (v.empty()) return -1;
			for (size_t k = 0; k < v.size(); k++)
			{
				if (!isdigit((unsigned char)v[k])) return -1;
			}
			errno = 0;
			n = strtoll(v.c_str(), &end, 10);
			if (errno == ERANGE || !end || *end != '\0' || n < 0) return -1;
			if (result >= 0 && result != n) return -1;
			result = n;
		}
		if (out) *out = result;
		return 1;
	}

	string ChttpMessage::status_line() const
	{
		char buf[64];

		snprintf(buf, sizeof(buf), "HTTP/1.1 %d ", this->status);
		return string(buf) + this->reason;
	}

	string ChttpMessage::header_block() const
	{
		string out;
		size_t i;

		for (i = 0; i < this->headers.size(); i++)
		{
			if (!valid_header_name(this->headers[i].first) ||
				!valid_header_value(this->headers[i].second)) continue;
			out += this->headers[i].first;
			out += ": ";
			out += this->headers[i].second;
			out += "\r\n";
		}
		return out;
	}

	string ChttpMessage::serialize_head() const
	{
		string out;

		if (this->type == (int)HttpMessageType::request)
		{
			out += this->method;
			out += " ";
			out += this->target.empty() ? "/" : this->target;
			out += " ";
			out += this->version.empty() ? "HTTP/1.1" : this->version;
			out += "\r\n";
		}
		else if (this->type == (int)HttpMessageType::response)
		{
			out += this->status_line();
			out += "\r\n";
		}
		out += this->header_block();
		out += "\r\n";
		return out;
	}

	string ChttpMessage::status_reason(int code)
	{
		switch (code)
		{
		case 100: return "Continue";
		case 101: return "Switching Protocols";
		case 200: return "OK";
		case 201: return "Created";
		case 202: return "Accepted";
		case 204: return "No Content";
		case 206: return "Partial Content";
		case 300: return "Multiple Choices";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 303: return "See Other";
		case 304: return "Not Modified";
		case 307: return "Temporary Redirect";
		case 308: return "Permanent Redirect";
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 408: return "Request Timeout";
		case 411: return "Length Required";
		case 413: return "Payload Too Large";
		case 414: return "URI Too Long";
		case 415: return "Unsupported Media Type";
		case 431: return "Request Header Fields Too Large";
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";
		default: return "Unknown";
		}
	}

	string ChttpMessage::date_now()
	{
		time_t now = time(nullptr);
		struct tm tmv;
		char buf[64];

#if WINDOWS_OS
		gmtime_s(&tmv, &now);
#else
		gmtime_r(&now, &tmv);
#endif
		strftime(buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S GMT", &tmv);
		return string(buf);
	}

} // namespace n_http
