#include "smtp.h"
#include "smtp_action.i"
#include "socket/socket_util.h"
#include "uri/uri_codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

#if WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#endif

namespace n_smtp {

	Csmtp::Csmtp()
	{
		this->my_init();
	}

	int Csmtp::my_init(void *p)
	{
		this->name = "Csmtp";
		this->alias = "smtp";
		this->timeout_ms = 30000;
		this->starttls = 0;
		this->insecure = 0;
		this->verbose = 0;
		this->print_help = 0;
		return 0;
	}

	size_t Csmtp::my_size()
	{
		return sizeof(Csmtp);
	}

	int Csmtp::read_file(const string &path, string &out, size_t max_size)
	{
		std::ifstream f(path.c_str(), std::ios::binary);
		std::streamoff n;

		out.clear();
		if (!f) return -1;
		f.seekg(0, std::ios::end);
		n = f.tellg();
		if (n < 0 || (unsigned long long)n > (unsigned long long)max_size) return -1;
		f.seekg(0, std::ios::beg);
		out.resize((size_t)n);
		if (n > 0)
		{
			f.read(&out[0], n);
			if (!f) return -1;
		}
		return 0;
	}

	int Csmtp::read_stdin(string &out, size_t max_size)
	{
		char buf[8192];

		out.clear();
		for (;;)
		{
			size_t got = fread(buf, 1, sizeof(buf), stdin);
			if (got > 0)
			{
				if (out.size() + got > max_size) return -1;
				out.append(buf, got);
			}
			if (got < sizeof(buf)) break;
		}
		return 0;
	}

	int Csmtp::open_session(CsmtpClient &client, bool &implicit_tls, string *err)
	{
		string scheme;
		string decoded;
		int port;
		string user;
		string pass;
		std::vector<string> caps;

		implicit_tls = false;
		if (0 != this->uri.parse(this->s_server) || !this->uri.valid)
		{
			if (err) *err = "invalid SMTP URL: " + this->uri.error;
			return -1;
		}
		scheme = CnetUtil::lower(this->uri.scheme);
		if (scheme != "smtp" && scheme != "smtps")
		{
			if (err) *err = "unsupported SMTP scheme: " + this->uri.scheme;
			return -1;
		}
		if (this->uri.host.empty())
		{
			if (err) *err = "SMTP URL has no host";
			return -1;
		}
		implicit_tls = (scheme == "smtps");
		port = implicit_tls ? 465 : 25;
		if (this->uri.has_port && !this->uri.port.empty()) port = atoi(this->uri.port.c_str());
		if (this->uri.has_userinfo && !this->uri.userinfo.empty())
		{
			if (0 != CuriCodec::decode(this->uri.userinfo, decoded, false, err)) return -1;
			{
				size_t colon = decoded.find(':');
				user = (colon == string::npos) ? decoded : decoded.substr(0, colon);
				pass = (colon == string::npos) ? string() : decoded.substr(colon + 1);
			}
		}
		if (!this->s_user.empty()) user = this->s_user;
		if (!this->s_pass.empty()) pass = this->s_pass;
		client.timeout_ms = this->timeout_ms;
		client.verbose = this->verbose != 0;
		if (0 != client.connect(this->uri.host_name(), port, implicit_tls,
			this->insecure != 0, this->timeout_ms, err))
		{
			return -1;
		}
		if (0 != client.ehlo(caps, nullptr))
		{
			if (this->starttls || !user.empty())
			{
				if (err) *err = "SMTP EHLO is required for STARTTLS/AUTH";
				return -1;
			}
			if (0 != client.command("HELO iwant.local", 250, err)) return -1;
			caps.clear();
		}
		if (this->starttls && !implicit_tls)
		{
			if (0 != client.starttls(this->insecure != 0, err)) return -1;
			if (0 != client.ehlo(caps, err)) return -1;
		}
		if (!user.empty())
		{
			if (0 != client.auth(user, pass, caps, err)) return -1;
		}
		return 0;
	}

	int Csmtp::do_send(void *p)
	{
		CsmtpClient client;
		CsmtpMessage message;
		string body;
		string err;
		bool implicit_tls;
		size_t i;
		size_t bytes;

		if (this->s_from.empty() || this->v_to.empty())
		{
			fprintf(stderr, "error: send needs --from and --to\n");
			return -1;
		}
		if (!this->s_file.empty())
		{
			if (0 != this->read_file(this->s_file, body, 16 * 1024 * 1024))
			{
				fprintf(stderr, "error: cannot read %s\n", this->s_file.c_str());
				return -1;
			}
		}
		else if (this->s_body == "-")
		{
			if (0 != this->read_stdin(body, 16 * 1024 * 1024))
			{
				fprintf(stderr, "error: stdin body too large\n");
				return -1;
			}
		}
		else
		{
			body = this->s_body;
		}
		message.from = this->s_from;
		message.to = this->v_to;
		message.subject = this->s_subject;
		message.body = body;
		message.headers = this->v_headers;
		if (0 != this->open_session(client, implicit_tls, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		if (0 != client.send(message, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		{
			string built;
			bytes = message.build(built, true, nullptr) == 0 ? built.size() : 0;
		}
		client.quit(nullptr);
		printf("smtp=OK server=%s accepted=%llu bytes=%llu\n",
			this->s_server.c_str(), (unsigned long long)this->v_to.size(),
			(unsigned long long)bytes);
		(void)i;
		return 0;
	}

	int Csmtp::do_verify(void *p)
	{
		CsmtpClient client;
		string err;
		string out;
		bool implicit_tls;

		if (this->s_verify.empty())
		{
			fprintf(stderr, "error: verify needs an address\n");
			return -1;
		}
		if (0 != this->open_session(client, implicit_tls, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		if (0 != client.verify(this->s_verify, out, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		client.quit(nullptr);
		printf("verify=OK address=%s reply=%s\n", this->s_verify.c_str(), out.c_str());
		return 0;
	}

	int Csmtp::do_help(void *p)
	{
		this->action_help(smtp_action, (int)SMTP_ACTION_COUNT);
		printf("\nexamples:\n");
		printf("  smtp send smtp://127.0.0.1:2525 --from a@x --to b@y --subject hi --body hello\n");
		printf("  smtp send smtps://127.0.0.1:2465 --from a@x --to b@y --insecure --body hi\n");
		printf("  smtp verify smtp://127.0.0.1:2525 b@y\n");
		return 0;
	}

	static int smtp_cli_int(const string &s, int min_value, int max_value, int *out)
	{
		long long v;
		if (!CnetUtil::parse_int(s, &v, min_value, max_value)) return -1;
		*out = (int)v;
		return 0;
	}

	int Csmtp::set_action_parameter(int argc, char *argv[])
	{
		int i;
		int positional = 0;

		this->s_server.clear();
		this->s_from.clear();
		this->s_subject.clear();
		this->s_body.clear();
		this->s_file.clear();
		this->s_user.clear();
		this->s_pass.clear();
		this->s_verify.clear();
		this->v_to.clear();
		this->v_headers.clear();
		this->timeout_ms = 30000;
		this->starttls = 0;
		this->insecure = 0;
		this->verbose = 0;
		this->print_help = 0;

		if (argc < 3 && this->action != (ACTION_T)SmtpAtcion::help)
		{
			this->action_help(smtp_action, (int)SMTP_ACTION_COUNT);
			return -1;
		}
		for (i = 2; i < argc; i++)
		{
			string arg = argv[i];

			if (arg.size() > 2 && arg[0] == '-' && arg[1] == '-')
			{
				string name = arg.substr(2);
				string value;
				bool needs_value = (name != "starttls" && name != "insecure" &&
					name != "verbose" && name != "help");
				if (needs_value)
				{
					if (i + 1 >= argc) { fprintf(stderr, "error: %s needs a value\n", arg.c_str()); return -1; }
					value = argv[++i];
				}
				if (name == "from") this->s_from = value;
				else if (name == "to")
				{
					size_t start = 0;
					while (start <= value.size())
					{
						size_t sep = value.find_first_of(",;", start);
						string item = CnetUtil::trim(sep == string::npos ? value.substr(start) :
							value.substr(start, sep - start));
						if (!item.empty()) this->v_to.push_back(item);
						if (sep == string::npos) break;
						start = sep + 1;
					}
				}
				else if (name == "subject") this->s_subject = value;
				else if (name == "body") this->s_body = value;
				else if (name == "file") this->s_file = value;
				else if (name == "user") this->s_user = value;
				else if (name == "pass") this->s_pass = value;
				else if (name == "header")
				{
					size_t colon = value.find(':');
					if (colon == string::npos || !CsmtpMessage::valid_header_value(value.substr(colon + 1)))
					{
						fprintf(stderr, "error: invalid header (need 'Name: Value')\n");
						return -1;
					}
					this->v_headers.push_back(std::make_pair(value.substr(0, colon), value.substr(colon + 1)));
				}
				else if (name == "timeout")
				{
					if (0 != smtp_cli_int(value, 1, 3600000, &this->timeout_ms)) { fprintf(stderr, "error: invalid timeout\n"); return -1; }
				}
				else if (name == "starttls") this->starttls = 1;
				else if (name == "insecure") this->insecure = 1;
				else if (name == "verbose") this->verbose = 1;
				else if (name == "help") this->print_help = 1;
				else { fprintf(stderr, "error: unknown option: %s\n", arg.c_str()); return -1; }
				continue;
			}

			if (this->action == (ACTION_T)SmtpAtcion::verify)
			{
				if (positional == 0) this->s_server = arg;
				else if (positional == 1) this->s_verify = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)SmtpAtcion::send)
			{
				if (positional == 0) this->s_server = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			positional++;
		}
		if (this->action == (ACTION_T)SmtpAtcion::help) return 0;
		if (this->s_server.empty())
		{
			this->action_help(smtp_action, (int)SMTP_ACTION_COUNT);
			return -1;
		}
		if (this->action == (ACTION_T)SmtpAtcion::send && (this->s_from.empty() || this->v_to.empty()))
		{
			fprintf(stderr, "error: send needs --from and --to\n");
			return -1;
		}
		if (this->action == (ACTION_T)SmtpAtcion::verify && this->s_verify.empty())
		{
			fprintf(stderr, "error: verify needs an address\n");
			return -1;
		}
		return 0;
	}

	int Csmtp::do_action(void *a)
	{
		if (this->print_help)
		{
			this->set_main_ret(this->do_help());
			return 0;
		}
		if (this->action == (ACTION_T)SmtpAtcion::send) { this->set_main_ret(this->do_send()); return 0; }
		if (this->action == (ACTION_T)SmtpAtcion::verify) { this->set_main_ret(this->do_verify()); return 0; }
		if (this->action == (ACTION_T)SmtpAtcion::help) { this->set_main_ret(this->do_help()); return 0; }
		return 0;
	}

	int Csmtp::deal_cmd(int argc, char *argv[])
	{
#if WINDOWS_OS
		_setmode(_fileno(stdout), _O_BINARY);
#endif
		if (argc < 2)
		{
			this->action_help(smtp_action, (int)SMTP_ACTION_COUNT);
			return -1;
		}
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		if (this->get_cmd(argc, argv, (char *)"silent") > 0) this->silent = 1;
		this->action = this->get_action(smtp_action, (int)SMTP_ACTION_COUNT, argv[1]);
		if (this->action == 0)
		{
			fprintf(stderr, "error: unknown action: %s\n", argv[1]);
			this->action_help(smtp_action, (int)SMTP_ACTION_COUNT);
			return -1;
		}
		if (0 != this->set_action_parameter(argc, argv)) return -1;
		this->do_action();
		return (this->main_return_value == 0) ? 0 : -1;
	}

} // namespace n_smtp

REGISTER_OBJECT_CLASS(Csmtp)

#ifndef SMTP_TEST
#define SMTP_TEST 0//1
#endif

#if SMTP_TEST
int main(int argc, char *argv[])
{
	Csmtp smtp;
	int ret;

	smtp.deal_cmd(argc, argv);
	ret = smtp.main_return_value;
	return ret < 0 ? 1 : ret;
}
#endif
