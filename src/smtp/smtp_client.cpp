#include "smtp_client.h"
#include "socket/socket_util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace n_smtp {

	static bool smtp_safe(const string &s)
	{
		return s.find('\r') == string::npos && s.find('\n') == string::npos;
	}

	static string smtp_reply_text(const std::vector<string> &lines)
	{
		string out;
		for (size_t i = 0; i < lines.size(); i++)
		{
			if (i) out += " | ";
			out += lines[i];
		}
		return out;
	}

	static bool smtp_cap_has(const std::vector<string> &caps, const string &token)
	{
		string want = CnetUtil::upper(token);
		for (size_t i = 0; i < caps.size(); i++)
		{
			std::vector<string> words = CnetUtil::split_ws(CnetUtil::upper(caps[i]));
			for (size_t k = 0; k < words.size(); k++)
			{
				if (words[k] == want) return true;
			}
		}
		return false;
	}

	static bool smtp_cap_auth(const std::vector<string> &caps, const string &mechanism)
	{
		string want = CnetUtil::upper(mechanism);
		for (size_t i = 0; i < caps.size(); i++)
		{
			string line = CnetUtil::upper(caps[i]);
			if (line.compare(0, 4, "AUTH") == 0)
			{
				if (line.find(want) != string::npos) return true;
			}
		}
		return false;
	}

	CsmtpClient::CsmtpClient()
	{
		this->my_init();
	}

	int CsmtpClient::my_init(void *p)
	{
		this->name = "CsmtpClient";
		this->alias = "smtp_client";
		this->timeout_ms = 30000;
		this->verbose = false;
		return 0;
	}

	size_t CsmtpClient::my_size()
	{
		return sizeof(CsmtpClient);
	}

	int CsmtpClient::read_reply(int &code, std::vector<string> &lines, string *err)
	{
		string line;
		int first = 0;
		int count = 0;
		bool multiline;

		code = 0;
		lines.clear();
		if (0 != this->io.recv_line(line, 4096, err))
		{
			if (err && err->empty()) *err = "SMTP connection closed";
			return -1;
		}
		if (line.size() < 3 || !isdigit((unsigned char)line[0]) ||
			!isdigit((unsigned char)line[1]) || !isdigit((unsigned char)line[2]))
		{
			if (err) *err = "malformed SMTP reply";
			return -1;
		}
		first = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
		code = first;
		lines.push_back(line);
		multiline = line.size() >= 4 && line[3] == '-';
		while (multiline)
		{
			if (++count > 100)
			{
				if (err) *err = "SMTP multiline reply too large";
				return -1;
			}
			if (0 != this->io.recv_line(line, 4096, err))
			{
				if (err && err->empty()) *err = "SMTP connection closed in reply";
				return -1;
			}
			lines.push_back(line);
			if (line.size() >= 4 && line[0] == (char)('0' + first / 100) &&
				line[1] == (char)('0' + (first / 10) % 10) &&
				line[2] == (char)('0' + first % 10) && line[3] == ' ')
			{
				multiline = false;
			}
		}
		return 0;
	}

	int CsmtpClient::command(const string &line, int expect_code, string *err)
	{
		int code;
		std::vector<string> lines;

		if (!smtp_safe(line))
		{
			if (err) *err = "SMTP command contains CR/LF";
			return -1;
		}
		if (this->verbose) fprintf(stderr, "> %s\n", line.c_str());
		if (0 != this->io.send_line(line, err)) return -1;
		if (0 != this->read_reply(code, lines, err)) return -1;
		if (this->verbose) fprintf(stderr, "< %d %s\n", code, smtp_reply_text(lines).c_str());
		if (expect_code > 0 && code != expect_code)
		{
			if (err) *err = "SMTP expected " + CnetUtil::int_to_string(expect_code) +
				", got " + CnetUtil::int_to_string(code) + ": " + smtp_reply_text(lines);
			return -1;
		}
		return 0;
	}

	int CsmtpClient::connect(const string &host, int port, bool implicit_tls, bool insecure,
		int timeout_ms, string *err)
	{
		int code;
		std::vector<string> lines;

		this->host_ = host;
		this->timeout_ms = timeout_ms;
		this->io.close();
		if (0 != this->io.connect_tcp(host, port, timeout_ms, err)) return -1;
		if (implicit_tls && 0 != this->io.start_tls(host, !insecure, err)) return -1;
		if (0 != this->read_reply(code, lines, err)) return -1;
		if (code != 220)
		{
			if (err) *err = "SMTP server did not send 220 greeting";
			return -1;
		}
		return 0;
	}

	int CsmtpClient::ehlo(std::vector<string> &capabilities, string *err)
	{
		int code;
		std::vector<string> lines;
		string host = "iwant.local";

		capabilities.clear();
		if (this->verbose) fprintf(stderr, "> EHLO %s\n", host.c_str());
		if (0 != this->io.send_line("EHLO " + host, err)) return -1;
		if (0 != this->read_reply(code, lines, err)) return -1;
		if (this->verbose) fprintf(stderr, "< %d %s\n", code, smtp_reply_text(lines).c_str());
		if (code != 250)
		{
			if (err) *err = smtp_reply_text(lines);
			return -1;
		}
		for (size_t i = 1; i < lines.size(); i++)
		{
			if (lines[i].size() >= 4) capabilities.push_back(lines[i].substr(4));
		}
		return 0;
	}

	int CsmtpClient::starttls(bool insecure, string *err)
	{
		if (0 != this->command("STARTTLS", 220, err)) return -1;
		if (0 != this->io.start_tls(this->host_, !insecure, err)) return -1;
		return 0;
	}

	int CsmtpClient::auth(const string &user, const string &pass,
		const std::vector<string> &capabilities, string *err)
	{
		if (user.empty()) return 0;
		if (!smtp_cap_has(capabilities, "AUTH") && !smtp_cap_auth(capabilities, "PLAIN") &&
			!smtp_cap_auth(capabilities, "LOGIN"))
		{
			if (err) *err = "SMTP server does not advertise AUTH";
			return -1;
		}
		if (smtp_cap_auth(capabilities, "PLAIN"))
		{
			string token = string(1, '\0') + user + string(1, '\0') + pass;
			if (0 != this->command("AUTH PLAIN " + CnetUtil::base64_encode(token), 235, err))
			{
				return -1;
			}
			return 0;
		}
		if (smtp_cap_auth(capabilities, "LOGIN"))
		{
			int code;
			std::vector<string> lines;
			if (0 != this->io.send_line("AUTH LOGIN", err)) return -1;
			if (0 != this->read_reply(code, lines, err)) return -1;
			if (code != 334) { if (err) *err = "AUTH LOGIN not accepted"; return -1; }
			if (0 != this->io.send_line(CnetUtil::base64_encode(user), err)) return -1;
			if (0 != this->read_reply(code, lines, err)) return -1;
			if (code != 334) { if (err) *err = "AUTH LOGIN username rejected"; return -1; }
			if (0 != this->io.send_line(CnetUtil::base64_encode(pass), err)) return -1;
			if (0 != this->read_reply(code, lines, err)) return -1;
			if (code != 235) { if (err) *err = "AUTH LOGIN password rejected"; return -1; }
			return 0;
		}
		if (err) *err = "no supported SMTP AUTH mechanism";
		return -1;
	}

	int CsmtpClient::data(const string &message, string *err)
	{
		string stuffed;
		size_t start = 0;

		while (start <= message.size())
		{
			size_t nl = message.find("\r\n", start);
			string line = (nl == string::npos) ? message.substr(start) :
				message.substr(start, nl - start);
			if (!line.empty() && line[0] == '.') stuffed.push_back('.');
			stuffed += line;
			if (nl == string::npos) break;
			stuffed += "\r\n";
			start = nl + 2;
		}
		if (stuffed.size() < 2 || stuffed.compare(stuffed.size() - 2, 2, "\r\n") != 0)
		{
			stuffed += "\r\n";
		}
		if (0 != this->io.send_text(stuffed, err)) return -1;
		if (0 != this->io.send_text(".\r\n", err)) return -1;
		{
			int code;
			std::vector<string> lines;
			if (0 != this->read_reply(code, lines, err)) return -1;
			if (code != 250)
			{
				if (err) *err = "SMTP DATA rejected: " + smtp_reply_text(lines);
				return -1;
			}
		}
		return 0;
	}

	int CsmtpClient::send(const CsmtpMessage &message, string *err)
	{
		std::vector<string> caps;
		std::vector<string> lines;
		string built;
		string from;
		string response;
		int code;
		int accepted = 0;
		int rejected = 0;
		bool eight_bit = false;
		bool has_size = false;
		long long size_limit = -1;

		if (0 != this->ehlo(caps, nullptr))
		{
			if (0 != this->command("HELO iwant.local", 250, err)) return -1;
			caps.clear();
		}
		eight_bit = smtp_cap_has(caps, "8BITMIME");
		for (size_t i = 0; i < caps.size(); i++)
		{
			std::vector<string> words = CnetUtil::split_ws(CnetUtil::upper(caps[i]));
			if (words.size() >= 2 && words[0] == "SIZE")
			{
				long long v;
				has_size = true;
				if (CnetUtil::parse_int(words[1], &v, 0, 0x7FFFFFFFFFFFFFFFLL)) size_limit = v;
			}
		}
		if (0 != message.build(built, eight_bit, err)) return -1;
		if (size_limit >= 0 && (long long)built.size() > size_limit)
		{
			if (err) *err = "message exceeds SMTP SIZE limit";
			return -1;
		}
		from = CsmtpMessage::mailbox(message.from);
		{
			string mail_line = "MAIL FROM:" + from;
			if (has_size) mail_line += " SIZE=" + CnetUtil::int_to_string((long long)built.size());
			if (0 != this->command(mail_line, 250, err)) return -1;
		}
		for (size_t i = 0; i < message.to.size(); i++)
		{
			int rc = 0;
			int rcode = 0;
			std::vector<string> rlines;
			string rcpt = "RCPT TO:" + CsmtpMessage::mailbox(message.to[i]);
			if (this->verbose) fprintf(stderr, "> %s\n", rcpt.c_str());
			if (0 == this->io.send_line(rcpt, nullptr) &&
				0 == this->read_reply(rcode, rlines, nullptr))
			{
				rc = rcode;
				if (this->verbose) fprintf(stderr, "< %d %s\n", rcode, smtp_reply_text(rlines).c_str());
			}
			if (rc == 250 || rc == 251) accepted++;
			else rejected++;
		}
		if (accepted == 0)
		{
			this->command("RSET", 250, nullptr);
			if (err) *err = "all SMTP recipients were rejected";
			return -1;
		}
		if (0 != this->command("DATA", 354, err))
		{
			this->command("RSET", 250, nullptr);
			return -1;
		}
		if (0 != this->data(built, err))
		{
			this->command("RSET", 250, nullptr);
			return -1;
		}
		(void)rejected;
		(void)response;
		(void)lines;
		(void)code;
		return 0;
	}

	int CsmtpClient::verify(const string &address, string &out, string *err)
	{
		int code;
		std::vector<string> lines;

		out.clear();
		if (!smtp_safe(address))
		{
			if (err) *err = "address contains CR/LF";
			return -1;
		}
		if (this->verbose) fprintf(stderr, "> VRFY %s\n", address.c_str());
		if (0 != this->io.send_line("VRFY " + address, err)) return -1;
		if (0 != this->read_reply(code, lines, err)) return -1;
		if (this->verbose) fprintf(stderr, "< %d %s\n", code, smtp_reply_text(lines).c_str());
		if (code != 250 && code != 251 && code != 252)
		{
			if (err) *err = "VRFY failed: " + smtp_reply_text(lines);
			return -1;
		}
		if (!lines.empty()) out = lines[0].size() > 4 ? lines[0].substr(4) : lines[0];
		return 0;
	}

	int CsmtpClient::quit(string *err)
	{
		this->command("QUIT", 221, nullptr);
		this->io.close();
		(void)err;
		return 0;
	}

} // namespace n_smtp
