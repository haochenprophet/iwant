#include "smtp_message.h"
#include "socket/socket_util.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace n_smtp {

	static bool smtp_header_name(const string &name)
	{
		static const char *extra = "!#$%&'*+-.^_`|~";
		if (name.empty()) return false;
		for (size_t i = 0; i < name.size(); i++)
		{
			unsigned char c = (unsigned char)name[i];
			if (!(isalnum(c) || strchr(extra, (int)c))) return false;
		}
		return true;
	}

	CsmtpMessage::CsmtpMessage()
	{
		this->my_init();
	}

	int CsmtpMessage::my_init(void *p)
	{
		this->name = "CsmtpMessage";
		this->alias = "smtp_message";
		return 0;
	}

	size_t CsmtpMessage::my_size()
	{
		return sizeof(CsmtpMessage);
	}

	void CsmtpMessage::clear_all()
	{
		this->from.clear();
		this->to.clear();
		this->subject.clear();
		this->body.clear();
		this->headers.clear();
	}

	bool CsmtpMessage::valid_header_value(const string &value)
	{
		for (size_t i = 0; i < value.size(); i++)
		{
			unsigned char c = (unsigned char)value[i];
			if (c == '\r' || c == '\n' || c == 0 || (c < 0x20 && c != '\t') || c == 0x7F)
			{
				return false;
			}
		}
		return true;
	}

	bool CsmtpMessage::valid_address(const string &address)
	{
		string a = CnetUtil::trim(address);
		size_t at;

		if (a.size() >= 2 && a[0] == '<' && a[a.size() - 1] == '>')
		{
			a = a.substr(1, a.size() - 2);
		}
		if (a.empty() || a.size() > 320) return false;
		for (size_t i = 0; i < a.size(); i++)
		{
			unsigned char c = (unsigned char)a[i];
			if (c <= 0x20 || c == 0x7F || c == '<' || c == '>' || c == '\r' || c == '\n')
			{
				return false;
			}
		}
		if (CnetUtil::iequals(a, "postmaster")) return true;
		at = a.find('@');
		if (at == string::npos || at == 0 || at + 1 >= a.size()) return false;
		if (a.find('@', at + 1) != string::npos) return false;
		return true;
	}

	string CsmtpMessage::mailbox(const string &address)
	{
		string a = CnetUtil::trim(address);
		if (!a.empty() && a[0] == '<') return a;
		return "<" + a + ">";
	}

	string CsmtpMessage::normalize_crlf(const string &in)
	{
		string out;
		size_t i;

		out.reserve(in.size() + in.size() / 16);
		for (i = 0; i < in.size(); i++)
		{
			char c = in[i];
			if (c == '\r')
			{
				if (i + 1 < in.size() && in[i + 1] == '\n')
				{
					out += "\r\n";
					i++;
				}
				else
				{
					out += "\r\n";
				}
			}
			else if (c == '\n')
			{
				out += "\r\n";
			}
			else
			{
				out.push_back(c);
			}
		}
		return out;
	}

	string CsmtpMessage::encode_subject(const string &subject)
	{
		bool ascii = true;
		size_t i;

		for (i = 0; i < subject.size(); i++)
		{
			unsigned char c = (unsigned char)subject[i];
			if (c < 0x20 || c >= 0x7F)
			{
				ascii = false;
				break;
			}
		}
		if (ascii) return subject;
		return "=?UTF-8?B?" + CnetUtil::base64_encode(subject) + "?=";
	}

	string CsmtpMessage::date_rfc5322()
	{
		time_t now = time(nullptr);
		struct tm tmv;
		char buf[64];

#if WINDOWS_OS
		gmtime_s(&tmv, &now);
#else
		gmtime_r(&now, &tmv);
#endif
		strftime(buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S +0000", &tmv);
		return string(buf);
	}

	string CsmtpMessage::message_id()
	{
		return "<" + CnetUtil::random_token(12) + "@iwant.local>";
	}

	int CsmtpMessage::build(string &out, bool eight_bit, string *err) const
	{
		string body_crlf;
		bool use_b64 = !eight_bit;
		size_t i;

		out.clear();
		if (!valid_address(this->from))
		{
			if (err) *err = "invalid From address";
			return -1;
		}
		if (this->to.empty())
		{
			if (err) *err = "no recipient";
			return -1;
		}
		for (i = 0; i < this->to.size(); i++)
		{
			if (!valid_address(this->to[i]))
			{
				if (err) *err = "invalid recipient address";
				return -1;
			}
		}
		if (!valid_header_value(this->subject))
		{
			if (err) *err = "subject contains CR/LF";
			return -1;
		}
		if (this->body.find('\0') != string::npos)
		{
			if (err) *err = "body contains NUL";
			return -1;
		}
		body_crlf = normalize_crlf(this->body);
		if (!use_b64)
		{
			size_t start = 0;
			while (start <= body_crlf.size())
			{
				size_t nl = body_crlf.find("\r\n", start);
				size_t len = (nl == string::npos) ? body_crlf.size() - start : nl - start;
				if (len > 998) { use_b64 = true; break; }
				if (nl == string::npos) break;
				start = nl + 2;
			}
		}
		if (use_b64)
		{
			string encoded = CnetUtil::base64_encode(body_crlf);
			body_crlf.clear();
			for (i = 0; i < encoded.size(); i += 76)
			{
				body_crlf += encoded.substr(i, 76);
				body_crlf += "\r\n";
			}
		}

		out += "Date: " + date_rfc5322() + "\r\n";
		out += "From: " + mailbox(this->from) + "\r\n";
		out += "To: ";
		for (i = 0; i < this->to.size(); i++)
		{
			if (i) out += ", ";
			out += mailbox(this->to[i]);
		}
		out += "\r\n";
		out += "Subject: " + encode_subject(this->subject) + "\r\n";
		out += "Message-ID: " + message_id() + "\r\n";
		out += "MIME-Version: 1.0\r\n";
		out += "Content-Type: text/plain; charset=UTF-8\r\n";
		out += string("Content-Transfer-Encoding: ") + (use_b64 ? "base64" : "8bit") + "\r\n";
		for (i = 0; i < this->headers.size(); i++)
		{
			if (!smtp_header_name(this->headers[i].first) ||
				!valid_header_value(this->headers[i].second))
			{
				if (err) *err = "invalid custom header";
				return -1;
			}
			out += this->headers[i].first + ": " + this->headers[i].second + "\r\n";
		}
		out += "\r\n";
		out += body_crlf;
		if (out.size() < 2 || out.compare(out.size() - 2, 2, "\r\n") != 0) out += "\r\n";
		return 0;
	}

} // namespace n_smtp
