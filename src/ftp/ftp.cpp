#include "ftp.h"
#include "ftp_action.i"
#include "socket/socket_util.h"
#include "uri/uri_codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#endif

namespace n_ftp {

	static string ftp_lower(const string &s)
	{
		return CnetUtil::lower(s);
	}

	static string ftp_basename(const string &path)
	{
		size_t slash = path.rfind('/');
		string name = (slash == string::npos) ? path : path.substr(slash + 1);
		return name.empty() ? string("download.bin") : name;
	}

	Cftp::Cftp()
	{
		this->my_init();
	}

	int Cftp::my_init(void *p)
	{
		this->name = "Cftp";
		this->alias = "ftp";
		this->timeout_ms = 30000;
		this->tls = 0;
		this->insecure = 0;
		this->trust_pasv_ip = 0;
		this->print_help = 0;
		return 0;
	}

	size_t Cftp::my_size()
	{
		return sizeof(Cftp);
	}

	int Cftp::open_session(CftpClient &client, string &path, bool &ascii, string *err)
	{
		string scheme;
		string user;
		string pass;
		string decoded;
		int port;

		ascii = false;
		path.clear();
		if (0 != this->uri.parse(this->s_url) || !this->uri.valid)
		{
			if (err) *err = "invalid FTP URL: " + this->uri.error;
			return -1;
		}
		scheme = ftp_lower(this->uri.scheme);
		if (scheme != "ftp" && scheme != "ftps")
		{
			if (err) *err = "unsupported FTP scheme: " + this->uri.scheme;
			return -1;
		}
		if (this->uri.host.empty())
		{
			if (err) *err = "FTP URL has no host";
			return -1;
		}
		port = (scheme == "ftps") ? 990 : 21;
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

		if (0 != CuriCodec::decode(this->uri.path, decoded, false, err)) return -1;
		{
			size_t type_at = decoded.rfind(";type=");
			if (type_at != string::npos)
			{
				string type = decoded.substr(type_at + 6);
				ascii = (!type.empty() && (type[0] == 'a' || type[0] == 'A'));
				decoded.erase(type_at);
			}
		}
		path = decoded;

		client.timeout_ms = this->timeout_ms;
		client.trust_pasv_ip = this->trust_pasv_ip != 0;
		if (0 != client.connect(this->uri.host_name(), port, this->timeout_ms,
			scheme == "ftps", this->tls != 0 && scheme == "ftp", this->insecure != 0, err))
		{
			return -1;
		}
		if (0 != client.login(user, pass, err)) return -1;
		if (ascii)
		{
			CftpReply reply;
			client.command("TYPE A", reply, nullptr);
		}
		return 0;
	}

	int Cftp::do_list(void *p)
	{
		CftpClient client;
		string path;
		string out;
		string err;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		if (0 != client.list(path, false, out, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		client.quit(nullptr);
		fwrite(out.data(), 1, out.size(), stdout);
		return 0;
	}

	int Cftp::do_get(void *p)
	{
		CftpClient client;
		string path;
		string err;
		string local = this->s_local;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		if (path.empty())
		{
			fprintf(stderr, "error: FTP URL has no path\n");
			client.quit(nullptr);
			return -1;
		}
		if (local.empty()) local = ftp_basename(path);
		if (0 != client.retr(path, local, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		client.quit(nullptr);
		printf("saved=%s\n", local.c_str());
		return 0;
	}

	int Cftp::do_put(void *p)
	{
		CftpClient client;
		string path;
		string err;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		if (path.empty() || this->s_local.empty())
		{
			fprintf(stderr, "error: put needs a remote path and a local file\n");
			client.quit(nullptr);
			return -1;
		}
		if (0 != client.stor(this->s_local, path, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			client.quit(nullptr);
			return -1;
		}
		client.quit(nullptr);
		printf("stored=%s remote=%s\n", this->s_local.c_str(), path.c_str());
		return 0;
	}

	int Cftp::do_delete(void *p)
	{
		CftpClient client;
		string path;
		string err;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (path.empty() || 0 != client.dele(path, &err)) { fprintf(stderr, "error: %s\n", err.empty() ? "empty path" : err.c_str()); client.quit(nullptr); return -1; }
		client.quit(nullptr);
		printf("deleted=%s\n", path.c_str());
		return 0;
	}

	int Cftp::do_mkdir(void *p)
	{
		CftpClient client;
		string path;
		string err;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (path.empty() || 0 != client.mkd(path, &err)) { fprintf(stderr, "error: %s\n", err.empty() ? "empty path" : err.c_str()); client.quit(nullptr); return -1; }
		client.quit(nullptr);
		printf("created=%s\n", path.c_str());
		return 0;
	}

	int Cftp::do_rmdir(void *p)
	{
		CftpClient client;
		string path;
		string err;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (path.empty() || 0 != client.rmd(path, &err)) { fprintf(stderr, "error: %s\n", err.empty() ? "empty path" : err.c_str()); client.quit(nullptr); return -1; }
		client.quit(nullptr);
		printf("removed=%s\n", path.c_str());
		return 0;
	}

	int Cftp::do_pwd(void *p)
	{
		CftpClient client;
		string path;
		string err;
		string out;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (0 != client.pwd(out, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); client.quit(nullptr); return -1; }
		client.quit(nullptr);
		printf("pwd=%s\n", out.c_str());
		return 0;
	}

	int Cftp::do_cd(void *p)
	{
		CftpClient client;
		string path;
		string err;
		string out;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (path.empty() || 0 != client.cwd(path, &err)) { fprintf(stderr, "error: %s\n", err.empty() ? "empty path" : err.c_str()); client.quit(nullptr); return -1; }
		if (0 != client.pwd(out, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); client.quit(nullptr); return -1; }
		client.quit(nullptr);
		printf("pwd=%s\n", out.c_str());
		return 0;
	}

	int Cftp::do_quote(void *p)
	{
		CftpClient client;
		string path;
		string err;
		CftpReply reply;
		bool ascii;

		if (0 != this->open_session(client, path, ascii, &err)) { fprintf(stderr, "error: %s\n", err.c_str()); return -1; }
		if (this->s_command.empty() || 0 != client.quote(this->s_command, reply, &err))
		{
			fprintf(stderr, "error: %s\n", err.empty() ? "empty command" : err.c_str());
			client.quit(nullptr);
			return -1;
		}
		client.quit(nullptr);
		printf("code=%d text=%s\n", reply.code, reply.text.c_str());
		return 0;
	}

	int Cftp::do_help(void *p)
	{
		this->action_help(ftp_action, (int)FTP_ACTION_COUNT);
		printf("\nexamples:\n");
		printf("  ftp list 'ftp://user:pass@127.0.0.1:2121/'\n");
		printf("  ftp get 'ftp://127.0.0.1:2121/a.txt' a.txt\n");
		printf("  ftp put 'ftp://127.0.0.1:2121/a.txt' a.txt\n");
		return 0;
	}

	static int ftp_cli_int(const string &s, int min_value, int max_value, int *out)
	{
		long long v;
		if (!CnetUtil::parse_int(s, &v, min_value, max_value)) return -1;
		*out = (int)v;
		return 0;
	}

	int Cftp::set_action_parameter(int argc, char *argv[])
	{
		int i;
		int positional = 0;

		this->s_url.clear();
		this->s_local.clear();
		this->s_command.clear();
		this->s_user.clear();
		this->s_pass.clear();
		this->timeout_ms = 30000;
		this->tls = 0;
		this->insecure = 0;
		this->trust_pasv_ip = 0;
		this->print_help = 0;

		if (argc < 3 && this->action != (ACTION_T)FtpAtcion::help)
		{
			this->action_help(ftp_action, (int)FTP_ACTION_COUNT);
			return -1;
		}
		for (i = 2; i < argc; i++)
		{
			string arg = argv[i];

			if (arg.size() > 2 && arg[0] == '-' && arg[1] == '-')
			{
				string name = arg.substr(2);
				string value;
				bool needs_value = (name != "tls" && name != "insecure" &&
					name != "trust-pasv-ip" && name != "help");
				if (needs_value)
				{
					if (i + 1 >= argc) { fprintf(stderr, "error: %s needs a value\n", arg.c_str()); return -1; }
					value = argv[++i];
				}
				if (name == "timeout")
				{
					if (0 != ftp_cli_int(value, 1, 3600000, &this->timeout_ms)) { fprintf(stderr, "error: invalid timeout\n"); return -1; }
				}
				else if (name == "user") this->s_user = value;
				else if (name == "pass") this->s_pass = value;
				else if (name == "tls") this->tls = 1;
				else if (name == "insecure") this->insecure = 1;
				else if (name == "trust-pasv-ip") this->trust_pasv_ip = 1;
				else if (name == "help") this->print_help = 1;
				else { fprintf(stderr, "error: unknown option: %s\n", arg.c_str()); return -1; }
				continue;
			}

			if (this->action == (ACTION_T)FtpAtcion::quote)
			{
				if (positional == 0) this->s_url = arg;
				else if (positional == 1) this->s_command = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)FtpAtcion::get)
			{
				if (positional == 0) this->s_url = arg;
				else if (positional == 1) this->s_local = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)FtpAtcion::put)
			{
				if (positional == 0) this->s_url = arg;
				else if (positional == 1) this->s_local = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action != (ACTION_T)FtpAtcion::help)
			{
				if (positional == 0) this->s_url = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			positional++;
		}
		if (this->action == (ACTION_T)FtpAtcion::help) return 0;
		if (this->s_url.empty())
		{
			this->action_help(ftp_action, (int)FTP_ACTION_COUNT);
			return -1;
		}
		if (this->action == (ACTION_T)FtpAtcion::put && this->s_local.empty())
		{
			fprintf(stderr, "error: put needs a local file\n");
			return -1;
		}
		if (this->action == (ACTION_T)FtpAtcion::quote && this->s_command.empty())
		{
			fprintf(stderr, "error: quote needs a command\n");
			return -1;
		}
		return 0;
	}

	int Cftp::do_action(void *a)
	{
		if (this->print_help)
		{
			this->set_main_ret(this->do_help());
			return 0;
		}
		if (this->action == (ACTION_T)FtpAtcion::list) { this->set_main_ret(this->do_list()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::get) { this->set_main_ret(this->do_get()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::put) { this->set_main_ret(this->do_put()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::_delete) { this->set_main_ret(this->do_delete()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::mkdir) { this->set_main_ret(this->do_mkdir()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::rmdir) { this->set_main_ret(this->do_rmdir()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::pwd) { this->set_main_ret(this->do_pwd()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::cd) { this->set_main_ret(this->do_cd()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::quote) { this->set_main_ret(this->do_quote()); return 0; }
		if (this->action == (ACTION_T)FtpAtcion::help) { this->set_main_ret(this->do_help()); return 0; }
		return 0;
	}

	int Cftp::deal_cmd(int argc, char *argv[])
	{
#if WINDOWS_OS
		_setmode(_fileno(stdout), _O_BINARY);
#endif
		if (argc < 2)
		{
			this->action_help(ftp_action, (int)FTP_ACTION_COUNT);
			return -1;
		}
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		if (this->get_cmd(argc, argv, (char *)"silent") > 0) this->silent = 1;
		this->action = this->get_action(ftp_action, (int)FTP_ACTION_COUNT, argv[1]);
		if (this->action == 0)
		{
			fprintf(stderr, "error: unknown action: %s\n", argv[1]);
			this->action_help(ftp_action, (int)FTP_ACTION_COUNT);
			return -1;
		}
		if (0 != this->set_action_parameter(argc, argv)) return -1;
		this->do_action();
		return (this->main_return_value == 0) ? 0 : -1;
	}

} // namespace n_ftp

REGISTER_OBJECT_CLASS(Cftp)

#ifndef FTP_TEST
#define FTP_TEST 0//1
#endif

#if FTP_TEST
int main(int argc, char *argv[])
{
	Cftp ftp;
	int ret;

	ftp.deal_cmd(argc, argv);
	ret = ftp.main_return_value;
	return ret < 0 ? 1 : ret;
}
#endif
