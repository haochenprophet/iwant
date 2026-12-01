#include "http_parser.h"
#include "http_def.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace n_http {

	static bool http_version_ok(const string &v)
	{
		size_t slash;
		size_t dot;
		size_t i;

		if (v.size() < 8 || 0 != v.compare(0, 5, "HTTP/")) return false;
		slash = 5;
		dot = v.find('.', slash);
		if (dot == string::npos || dot == slash || dot + 1 >= v.size()) return false;
		for (i = slash; i < v.size(); i++)
		{
			if (i == dot) continue;
			if (!isdigit((unsigned char)v[i])) return false;
		}
		return true;
	}

	static int http_hex_size(const string &s, long long *out)
	{
		long long value = 0;
		size_t i = 0;

		while (i < s.size() && isspace((unsigned char)s[i])) i++;
		if (i >= s.size()) return -1;
		for (; i < s.size(); i++)
		{
			int d;
			unsigned char c = (unsigned char)s[i];
			if (c >= '0' && c <= '9') d = c - '0';
			else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
			else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
			else break;
			if (value > (0x7FFFFFFFFFFFFFFFLL - d) / 16) return -1;
			value = value * 16 + d;
		}
		while (i < s.size() && isspace((unsigned char)s[i])) i++;
		if (i != s.size()) return -1;
		if (out) *out = value;
		return 0;
	}

	ChttpParser::ChttpParser()
	{
		this->my_init();
	}

	int ChttpParser::my_init(void *p)
	{
		this->name = "ChttpParser";
		this->alias = "http_parser";
		return 0;
	}

	size_t ChttpParser::my_size()
	{
		return sizeof(ChttpParser);
	}

	int ChttpParser::parse_start_line(const string &line, ChttpMessage &msg, string *err)
	{
		if (line.empty())
		{
			if (err) *err = "empty start line";
			return -1;
		}
		if (0 == line.compare(0, 5, "HTTP/"))
		{
			size_t sp1 = line.find(' ');
			size_t sp2 = (sp1 == string::npos) ? string::npos : line.find(' ', sp1 + 1);
			string status_text;

			msg.type = (int)HttpMessageType::response;
			msg.version = line.substr(0, sp1);
			if (sp1 == string::npos || !http_version_ok(msg.version))
			{
				if (err) *err = "bad response version";
				return -1;
			}
			status_text = (sp2 == string::npos) ? line.substr(sp1 + 1) :
				line.substr(sp1 + 1, sp2 - sp1 - 1);
			if (status_text.size() != 3)
			{
				if (err) *err = "status code must be three digits";
				return -1;
			}
			for (size_t i = 0; i < status_text.size(); i++)
			{
				if (!isdigit((unsigned char)status_text[i]))
				{
					if (err) *err = "non-digit status code";
					return -1;
				}
			}
			msg.status = atoi(status_text.c_str());
			msg.reason = (sp2 == string::npos) ? ChttpMessage::status_reason(msg.status) :
				line.substr(sp2 + 1);
			if (!ChttpMessage::valid_header_value(msg.reason))
			{
				if (err) *err = "bad reason phrase";
				return -1;
			}
			return 0;
		}
		else
		{
			size_t sp1 = line.find(' ');
			size_t sp2 = (sp1 == string::npos) ? string::npos : line.find(' ', sp1 + 1);

			if (sp1 == string::npos || sp2 == string::npos)
			{
				if (err) *err = "bad request line";
				return -1;
			}
			msg.type = (int)HttpMessageType::request;
			msg.method = line.substr(0, sp1);
			msg.target = line.substr(sp1 + 1, sp2 - sp1 - 1);
			msg.version = line.substr(sp2 + 1);
			if (!ChttpMessage::is_token(msg.method) || msg.target.empty() ||
				!http_version_ok(msg.version))
			{
				if (err) *err = "bad request line";
				return -1;
			}
			return 0;
		}
	}

	int ChttpParser::parse_head(const string &head, ChttpMessage &msg, string *err)
	{
		std::vector<string> lines;
		size_t start = 0;
		size_t i;
		int header_count = 0;

		msg.clear_all();
		while (start <= head.size())
		{
			size_t nl = head.find('\n', start);
			string line = (nl == string::npos) ? head.substr(start) : head.substr(start, nl - start);
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (nl == string::npos)
			{
				if (!line.empty()) lines.push_back(line);
				break;
			}
			lines.push_back(line);
			start = nl + 1;
			if (line.empty()) break;
		}
		if (lines.empty() || lines[0].empty())
		{
			if (err) *err = "missing start line";
			return -1;
		}
		if (0 != this->parse_start_line(lines[0], msg, err)) return -1;
		for (i = 1; i < lines.size(); i++)
		{
			const string &line = lines[i];
			size_t colon;
			string name;
			string value;

			if (line.empty()) break;
			if (line[0] == ' ' || line[0] == '\t')
			{
				if (err) *err = "obsolete header folding is rejected";
				return -1;
			}
			colon = line.find(':');
			if (colon == string::npos)
			{
				if (err) *err = "header without colon";
				return -1;
			}
			name = line.substr(0, colon);
			value = line.substr(colon + 1);
			if (0 != msg.add_header(name, value))
			{
				if (err) *err = "invalid header field";
				return -1;
			}
			header_count++;
			if (header_count > HTTP_MAX_HEADERS)
			{
				if (err) *err = "too many headers";
				return -1;
			}
		}
		return 0;
	}

	int ChttpParser::read_head(CnetStream &io, ChttpMessage &msg, string *err)
	{
		string head;
		string line;
		int rc;
		int count = 0;

		msg.clear_all();
		rc = io.recv_line(line, HTTP_MAX_LINE, err);
		if (rc != 0)
		{
			if (err && err->empty()) *err = (rc == 1) ? "connection closed before response" : "read start line failed";
			return -1;
		}
		if (line.empty())
		{
			if (err) *err = "empty start line";
			return -1;
		}
		if (0 != this->parse_start_line(line, msg, err)) return -1;
		head += line;
		head += "\r\n";

		for (;;)
		{
			rc = io.recv_line(line, HTTP_MAX_LINE, err);
			if (rc != 0)
			{
				if (err && err->empty()) *err = "connection closed in headers";
				return -1;
			}
			head += line;
			head += "\r\n";
			if (head.size() > HTTP_MAX_HEADER_BYTES)
			{
				if (err) *err = "header block too large";
				return -1;
			}
			if (line.empty()) break;
			if (line[0] == ' ' || line[0] == '\t')
			{
				if (err) *err = "obsolete header folding is rejected";
				return -1;
			}
			{
				size_t colon = line.find(':');
				string name;
				string value;

				if (colon == string::npos)
				{
					if (err) *err = "header without colon";
					return -1;
				}
				name = line.substr(0, colon);
				value = line.substr(colon + 1);
				if (0 != msg.add_header(name, value))
				{
					if (err) *err = "invalid header field";
					return -1;
				}
			}
			count++;
			if (count > HTTP_MAX_HEADERS)
			{
				if (err) *err = "too many headers";
				return -1;
			}
		}
		return 0;
	}

	int ChttpParser::read_body_length(CnetStream &io, long long length, string &body,
		size_t max_body, string *err)
	{
		body.clear();
		if (length < 0)
		{
			if (err) *err = "negative content length";
			return -1;
		}
		if ((unsigned long long)length > (unsigned long long)max_body)
		{
			if (err) *err = "body too large";
			return -1;
		}
		body.resize((size_t)length);
		if (length == 0) return 0;
		if (0 != io.recv_exact(&body[0], (size_t)length, err))
		{
			if (err && err->empty()) *err = "short body";
			return -1;
		}
		return 0;
	}

	int ChttpParser::read_chunked(CnetStream &io, string &body, size_t max_body,
		string *err)
	{
		body.clear();
		for (;;)
		{
			string line;
			string size_text;
			long long size = 0;
			size_t semi;
			int rc = io.recv_line(line, HTTP_MAX_LINE, err);

			if (rc != 0)
			{
				if (err && err->empty()) *err = "connection closed in chunk header";
				return -1;
			}
			semi = line.find(';');
			size_text = (semi == string::npos) ? line : line.substr(0, semi);
			if (0 != http_hex_size(size_text, &size))
			{
				if (err) *err = "invalid chunk size";
				return -1;
			}
			if (size == 0)
			{
				// Trailer fields are read and discarded, bounded by the same
				// header limits; the empty line ends the message.
				int trailer_count = 0;
				while (trailer_count <= HTTP_MAX_HEADERS)
				{
					if (0 != io.recv_line(line, HTTP_MAX_LINE, err))
					{
						if (err && err->empty()) *err = "connection closed in trailers";
						return -1;
					}
					if (line.empty()) return 0;
					if (line[0] == ' ' || line[0] == '\t')
					{
						if (err) *err = "obsolete trailer folding";
						return -1;
					}
					trailer_count++;
				}
				if (err) *err = "too many trailers";
				return -1;
			}
			if (body.size() + (size_t)size > max_body)
			{
				if (err) *err = "body too large";
				return -1;
			}
			{
				size_t left = (size_t)size;
				char buf[8192];
				while (left > 0)
				{
					size_t chunk = left > sizeof(buf) ? sizeof(buf) : left;
					if (0 != io.recv_exact(buf, chunk, err))
					{
						if (err && err->empty()) *err = "short chunk";
						return -1;
					}
					body.append(buf, chunk);
					left -= chunk;
				}
			}
			{
				char crlf[2];
				if (0 != io.recv_exact(crlf, 2, err))
				{
					if (err && err->empty()) *err = "short chunk terminator";
					return -1;
				}
				if (crlf[0] != '\r' || crlf[1] != '\n')
				{
					if (err) *err = "chunk not followed by CRLF";
					return -1;
				}
			}
		}
	}

	int ChttpParser::read_message(CnetStream &io, ChttpMessage &msg, bool no_body,
		size_t max_body, string *err)
	{
		long long length = 0;
		int has_length;

		if (0 != this->read_head(io, msg, err)) return -1;
		if (max_body == 0) max_body = HTTP_MAX_BODY_BYTES;

		if (no_body || msg.status == 204 || msg.status == 304 ||
			(msg.status >= 100 && msg.status < 200))
		{
			return 0;
		}
		if (msg.is_chunked())
		{
			if (msg.content_length(nullptr) != 0)
			{
				if (err) *err = "both Transfer-Encoding and Content-Length (request smuggling)";
				return -1;
			}
			return this->read_chunked(io, msg.body, max_body, err);
		}
		has_length = msg.content_length(&length);
		if (has_length < 0)
		{
			if (err) *err = "invalid Content-Length";
			return -1;
		}
		if (has_length == 1)
		{
			return this->read_body_length(io, length, msg.body, max_body, err);
		}
		if (msg.type == (int)HttpMessageType::response)
		{
			if (max_body > 0 && max_body > HTTP_MAX_BODY_BYTES) max_body = HTTP_MAX_BODY_BYTES;
			return io.recv_until_close(msg.body, max_body, err);
		}
		return 0;
	}

} // namespace n_http
