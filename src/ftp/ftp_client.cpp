#include "ftp_client.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

namespace n_ftp {

	static bool ftp_safe_arg(const string &s)
	{
		return s.find('\r') == string::npos && s.find('\n') == string::npos;
	}

	static int ftp_parse_pasv(const string &text, string &host, int &port)
	{
		size_t begin = text.find('(');
		size_t end = text.find(')', begin == string::npos ? 0 : begin);
		std::vector<int> parts;
		size_t start;

		if (begin == string::npos || end == string::npos || end <= begin) return -1;
		start = begin + 1;
		while (start < end)
		{
			size_t comma = text.find(',', start);
			if (comma == string::npos || comma > end) comma = end;
			string item = text.substr(start, comma - start);
			char *ep = nullptr;
			long v = strtol(item.c_str(), &ep, 10);
			if (!ep || *ep != '\0' || v < 0 || v > 255) return -1;
			parts.push_back((int)v);
			if (comma == end) break;
			start = comma + 1;
		}
		if (parts.size() != 6) return -1;
		char buf[64];
		snprintf(buf, sizeof(buf), "%d.%d.%d.%d", parts[0], parts[1], parts[2], parts[3]);
		host = buf;
		port = parts[4] * 256 + parts[5];
		return (port > 0 && port <= 65535) ? 0 : -1;
	}

	static int ftp_parse_epsv(const string &text, int &port)
	{
		size_t begin = text.find("(|||");
		size_t end;
		string digits;

		if (begin == string::npos) return -1;
		begin += 4;
		end = text.find('|', begin);
		if (end == string::npos) return -1;
		digits = text.substr(begin, end - begin);
		if (digits.empty()) return -1;
		for (size_t i = 0; i < digits.size(); i++)
		{
			if (!isdigit((unsigned char)digits[i])) return -1;
		}
		port = atoi(digits.c_str());
		return (port > 0 && port <= 65535) ? 0 : -1;
	}

	CftpClient::CftpClient()
	{
		this->my_init();
	}

	int CftpClient::my_init(void *p)
	{
		this->name = "CftpClient";
		this->alias = "ftp_client";
		this->port = 21;
		this->timeout_ms = 30000;
		this->trust_pasv_ip = false;
		this->insecure = false;
		return 0;
	}

	size_t CftpClient::my_size()
	{
		return sizeof(CftpClient);
	}

	int CftpClient::read_reply(CftpReply &reply, string *err)
	{
		string line;
		int rc;
		int first_code = 0;
		int lines = 0;
		size_t bytes = 0;
		bool multiline = false;

		reply.clear_all();
		rc = this->ctrl.recv_line(line, 4096, err);
		if (rc != 0)
		{
			if (err && err->empty()) *err = "connection closed before FTP reply";
			return -1;
		}
		first_code = reply.parse_line(line);
		if (first_code < 0)
		{
			if (err) *err = "malformed FTP reply";
			return -1;
		}

		bytes += line.size();
		multiline = line.size() >= 4 && line[3] == '-';
		while (multiline)
		{
			if (++lines > 100 || bytes > 65536)
			{
				if (err) *err = "FTP multiline reply too large";
				return -1;
			}
			rc = this->ctrl.recv_line(line, 4096, err);
			if (rc != 0)
			{
				if (err && err->empty()) *err = "connection closed in FTP reply";
				return -1;
			}
			bytes += line.size();
			reply.parse_line(line);
			reply.code = first_code;
			if (line.size() >= 4 && line[0] == (char)('0' + first_code / 100) &&
				line[1] == (char)('0' + (first_code / 10) % 10) &&
				line[2] == (char)('0' + first_code % 10) && line[3] == ' ')
			{
				multiline = false;
			}
		}
		return 0;
	}

	int CftpClient::command(const string &line, CftpReply &reply, string *err)
	{
		if (!ftp_safe_arg(line))
		{
			if (err) *err = "FTP command contains CR/LF";
			return -1;
		}

		if (0 != this->ctrl.send_line(line, err)) return -1;
		return this->read_reply(reply, err);
	}

	int CftpClient::connect(const string &host, int port, int timeout_ms,
		bool implicit_tls, bool explicit_tls, bool insecure, string *err)
	{
		CftpReply reply;

		this->host = host;
		this->port = port;
		this->timeout_ms = timeout_ms;
		this->insecure = insecure;
		this->ctrl.close();
		if (0 != this->ctrl.connect_tcp(host, port, timeout_ms, err)) return -1;
		this->peer_ip = this->ctrl.peer_ip_;
		if (implicit_tls)
		{
			if (0 != this->ctrl.start_tls(host, !insecure, err)) return -1;
		}
		if (0 != this->read_reply(reply, err)) return -1;
		if (reply.code == 120)
		{
			if (0 != this->read_reply(reply, err)) return -1;
		}
		if (reply.code != 220)
		{
			if (err) *err = "FTP server did not send 220 greeting";
			return -1;
		}
		if (explicit_tls && !implicit_tls)
		{
			if (0 != this->command("AUTH TLS", reply, err)) return -1;
			if (reply.code != 234)
			{
				if (err) *err = "FTP server refused AUTH TLS";
				return -1;
			}
			if (0 != this->ctrl.start_tls(host, !insecure, err)) return -1;
		}
		return 0;
	}

	int CftpClient::login(const string &user, const string &pass, string *err)
	{
		CftpReply reply;
		string u = user.empty() ? "anonymous" : user;
		string p = pass.empty() ? "anonymous@" : pass;

		if (!ftp_safe_arg(u) || !ftp_safe_arg(p))
		{
			if (err) *err = "FTP credentials contain CR/LF";
			return -1;
		}
		this->user = u;
		this->pass = p;
		if (0 != this->command("USER " + u, reply, err)) return -1;
		if (reply.code == 331)
		{
			if (0 != this->command("PASS " + p, reply, err)) return -1;
		}
		if (reply.code != 230 && reply.code != 202)
		{
			if (err) *err = "FTP login failed: " + reply.text;
			return -1;
		}
		if (0 != this->command("TYPE I", reply, err)) return -1;
		if (!reply.positive())
		{
			if (err) *err = "FTP TYPE I failed";
			return -1;
		}
		return 0;
	}

	int CftpClient::open_data(CnetStream &data, string *err)
	{
		CftpReply reply;
		int port = 0;
		string host;

		if (0 == this->command("EPSV", reply, nullptr) && reply.code == 229 &&
			0 == ftp_parse_epsv(reply.text, port))
		{
			host = this->peer_ip;
		}
		else if (0 == this->command("PASV", reply, nullptr) && reply.code == 227)
		{
			string passive_host;
			if (0 != ftp_parse_pasv(reply.text, passive_host, port))
			{
				if (err) *err = "malformed PASV reply";
				return -1;
			}
			host = this->trust_pasv_ip ? passive_host : this->peer_ip;
		}
		else
		{
			if (err) *err = "FTP server refused EPSV and PASV";
			return -1;
		}
		if (host.empty())
		{
			if (err) *err = "empty FTP data host";
			return -1;
		}
		return data.connect_tcp(host, port, this->timeout_ms, err);
	}

	int CftpClient::expect_transfer(const string &command_line, CnetStream &data,
		string *err)
	{
		CftpReply reply;

		if (0 != this->command(command_line, reply, err)) return -1;
		if (!reply.intermediate() && !reply.positive())
		{
			if (err) *err = "FTP transfer refused: " + reply.text;
			return -1;
		}
		(void)data;
		return 0;
	}

	int CftpClient::list(const string &path, bool names, string &out, string *err)
	{
		CftpReply reply;
		CnetStream data;
		string cmd = names ? "NLST" : "LIST";

		out.clear();
		if (!path.empty()) cmd += " " + path;
		if (0 != this->open_data(data, err)) return -1;
		if (0 != this->expect_transfer(cmd, data, err)) { data.close(); return -1; }
		if (0 != data.recv_until_close(out, 16 * 1024 * 1024, err)) { data.close(); return -1; }
		data.close();
		if (0 != this->read_reply(reply, err)) return -1;
		if (!reply.positive())
		{
			if (err) *err = "FTP LIST failed: " + reply.text;
			return -1;
		}
		return 0;
	}

	int CftpClient::retr(const string &path, const string &local_file, string *err)
	{
		CftpReply reply;
		CnetStream data;
		std::ofstream out(local_file.c_str(), std::ios::binary | std::ios::trunc);

		if (!out)
		{
			if (err) *err = "cannot open local output file";
			return -1;
		}
		if (0 != this->open_data(data, err)) return -1;
		if (0 != this->expect_transfer("RETR " + path, data, err)) { data.close(); return -1; }
		for (;;)
		{
			char buf[8192];
			size_t got = 0;
			int rc = data.recv_some(buf, sizeof(buf), &got, err);
			if (rc == 1) break;
			if (rc < 0) { data.close(); return -1; }
			if (got > 0)
			{
				out.write(buf, (std::streamsize)got);
				if (!out) { data.close(); if (err) *err = "local write failed"; return -1; }
			}
		}
		data.close();
		out.close();
		if (!out)
		{
			if (err) *err = "local close failed";
			return -1;
		}
		if (0 != this->read_reply(reply, err)) return -1;
		if (!reply.positive())
		{
			if (err) *err = "FTP RETR failed: " + reply.text;
			return -1;
		}
		return 0;
	}

	int CftpClient::stor(const string &local_file, const string &path, string *err)
	{
		CftpReply reply;
		CnetStream data;
		std::ifstream in(local_file.c_str(), std::ios::binary);

		if (!in)
		{
			if (err) *err = "cannot open local input file";
			return -1;
		}
		if (0 != this->open_data(data, err)) return -1;
		if (0 != this->expect_transfer("STOR " + path, data, err)) { data.close(); return -1; }
		for (;;)
		{
			char buf[8192];
			in.read(buf, sizeof(buf));
			std::streamsize got = in.gcount();
			if (got > 0)
			{
				if (0 != data.send_all(buf, (size_t)got, err)) { data.close(); return -1; }
			}
			if (!in) break;
		}
		if (in.bad())
		{
			data.close();
			if (err) *err = "local read failed";
			return -1;
		}
		data.shutdown_write(nullptr);
		data.close();
		if (0 != this->read_reply(reply, err)) return -1;
		if (!reply.positive())
		{
			if (err) *err = "FTP STOR failed: " + reply.text;
			return -1;
		}
		return 0;
	}

	int CftpClient::dele(const string &path, string *err)
	{
		CftpReply reply;
		if (0 != this->command("DELE " + path, reply, err)) return -1;
		if (!reply.positive()) { if (err) *err = "FTP DELE failed: " + reply.text; return -1; }
		return 0;
	}

	int CftpClient::mkd(const string &path, string *err)
	{
		CftpReply reply;
		if (0 != this->command("MKD " + path, reply, err)) return -1;
		if (!reply.positive()) { if (err) *err = "FTP MKD failed: " + reply.text; return -1; }
		return 0;
	}

	int CftpClient::rmd(const string &path, string *err)
	{
		CftpReply reply;
		if (0 != this->command("RMD " + path, reply, err)) return -1;
		if (!reply.positive()) { if (err) *err = "FTP RMD failed: " + reply.text; return -1; }
		return 0;
	}

	int CftpClient::cwd(const string &path, string *err)
	{
		CftpReply reply;
		if (0 != this->command("CWD " + path, reply, err)) return -1;
		if (!reply.positive()) { if (err) *err = "FTP CWD failed: " + reply.text; return -1; }
		return 0;
	}

	int CftpClient::pwd(string &out, string *err)
	{
		CftpReply reply;

		out.clear();
		if (0 != this->command("PWD", reply, err)) return -1;
		if (!reply.positive()) { if (err) *err = "FTP PWD failed: " + reply.text; return -1; }
		out = reply.text;
		if (!out.empty() && out[0] == '"')
		{
			size_t end = out.find('"', 1);
			if (end != string::npos) out = out.substr(1, end - 1);
		}
		return 0;
	}

	int CftpClient::quit(string *err)
	{
		CftpReply reply;
		this->command("QUIT", reply, nullptr);
		this->ctrl.close();
		(void)err;
		return 0;
	}

	int CftpClient::quote(const string &line, CftpReply &reply, string *err)
	{
		return this->command(line, reply, err);
	}

} // namespace n_ftp
