#include "http.h"
#include "http_action.i"
#include "http_client.h"
#include "http_message.h"
#include "http_parser.h"
#include "http_server.h"
#include "socket/socket_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

#if WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#endif

namespace n_http {

	Chttp::Chttp()
	{
		this->my_init();
	}

	int Chttp::my_init(void *p)
	{
		this->name = "Chttp";
		this->alias = "http";
		this->version = HTTP_VERSION;
		this->timeout_ms = HTTP_DEFAULT_TIMEOUT;
		this->max_redirects = HTTP_MAX_REDIRECTS;
		this->insecure = 0;
		this->include_headers = 0;
		this->fail_on_status = 0;
		this->once = 0;
		this->verbose = 0;
		this->port = 8080;
		this->print_help = 0;
		return 0;
	}

	size_t Chttp::my_size()
	{
		return sizeof(Chttp);
	}

	int Chttp::read_file(const string &path, string &out, size_t max_size)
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

	int Chttp::write_file(const string &path, const string &data)
	{
		std::ofstream f(path.c_str(), std::ios::binary | std::ios::trunc);

		if (!f) return -1;
		if (!data.empty()) f.write(data.data(), data.size());
		if (!f) return -1;
		return 0;
	}

	int Chttp::print_response(const void *data, size_t size, bool head_only)
	{
		const ChttpMessage *resp = (const ChttpMessage *)data;

		if (!resp) return -1;
		if (this->include_headers || head_only)
		{
			string head = resp->status_line() + "\r\n" + resp->header_block() + "\r\n";
			fwrite(head.data(), 1, head.size(), stdout);
		}
		if (head_only) return 0;
		if (!this->s_output.empty())
		{
			if (0 != this->write_file(this->s_output, resp->body))
			{
				fprintf(stderr, "error: cannot write %s\n", this->s_output.c_str());
				return -1;
			}
			printf("saved=%s status=%d bytes=%llu\n", this->s_output.c_str(),
				resp->status, (unsigned long long)resp->body.size());
			return 0;
		}
		if (!resp->body.empty()) fwrite(resp->body.data(), 1, resp->body.size(), stdout);
		(void)size;
		return 0;
	}

	int Chttp::run_method(const string &method)
	{
		ChttpClient client;
		ChttpMessage response;
		std::vector<std::pair<string, string> > headers = this->v_headers;
		string err;
		size_t i;

		client.timeout_ms = this->timeout_ms;
		client.max_redirects = this->max_redirects;
		client.insecure = this->insecure != 0;
		client.verbose = this->verbose != 0;
		if (!this->s_user.empty())
		{
			bool has = false;
			for (i = 0; i < headers.size(); i++)
			{
				if (ChttpMessage::lower(headers[i].first) == "authorization") has = true;
			}
			if (!has)
			{
				headers.push_back(std::make_pair("Authorization",
					"Basic " + CnetUtil::base64_encode(this->s_user)));
			}
		}
		if (!this->s_body.empty() && !this->s_content_type.empty())
		{
			bool has = false;
			for (i = 0; i < headers.size(); i++)
			{
				if (ChttpMessage::lower(headers[i].first) == "content-type") has = true;
			}
			if (!has) headers.push_back(std::make_pair("Content-Type", this->s_content_type));
		}
		if (0 != client.fetch(method, this->s_url, this->s_body, headers, response, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		if (this->fail_on_status && response.status >= 400)
		{
			fprintf(stderr, "error: HTTP status %d\n", response.status);
			return -1;
		}
		return this->print_response(&response, response.body.size(), method == "HEAD");
	}

	int Chttp::do_get(void *p)
	{
		return this->run_method("GET");
	}

	int Chttp::do_head(void *p)
	{
		return this->run_method("HEAD");
	}

	int Chttp::do_post(void *p)
	{
		return this->run_method("POST");
	}

	int Chttp::do_put(void *p)
	{
		return this->run_method("PUT");
	}

	int Chttp::do_delete(void *p)
	{
		return this->run_method("DELETE");
	}

	int Chttp::do_request(void *p)
	{
		if (!ChttpMessage::is_token(this->s_method))
		{
			fprintf(stderr, "error: invalid method\n");
			return -1;
		}
		return this->run_method(this->s_method);
	}

	int Chttp::do_serve(void *p)
	{
		ChttpServer server;
		string err;

		server.bind_host = this->s_bind.empty() ? "127.0.0.1" : this->s_bind;
		server.doc_root = this->s_doc_root;
		server.port = this->port;
		server.max_requests = this->once ? 1 : 0;
		server.verbose = this->verbose != 0;
		if (0 != server.serve(&err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		return 0;
	}

	int Chttp::do_parse(void *p)
	{
		string raw;
		size_t head_end;
		ChttpMessage msg;
		ChttpParser parser;
		string err;

		if (0 != this->read_file(this->s_parse_file, raw, 1024 * 1024))
		{
			fprintf(stderr, "error: cannot read %s\n", this->s_parse_file.c_str());
			return -1;
		}
		head_end = raw.find("\r\n\r\n");
		if (head_end != string::npos) head_end += 4;
		else
		{
			head_end = raw.find("\n\n");
			if (head_end != string::npos) head_end += 2;
			else head_end = raw.size();
		}
		if (0 != parser.parse_head(raw.substr(0, head_end), msg, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		printf("type=%s\n", msg.type == (int)HttpMessageType::request ? "request" : "response");
		if (msg.type == (int)HttpMessageType::request)
		{
			printf("method=%s target=%s version=%s\n", msg.method.c_str(),
				msg.target.c_str(), msg.version.c_str());
		}
		else
		{
			printf("version=%s status=%d reason=%s\n", msg.version.c_str(),
				msg.status, msg.reason.c_str());
		}
		printf("headers=%llu\n", (unsigned long long)msg.headers.size());
		for (size_t i = 0; i < msg.headers.size(); i++)
		{
			printf("header=%s: %s\n", msg.headers[i].first.c_str(), msg.headers[i].second.c_str());
		}
		printf("body_bytes=%llu\n", (unsigned long long)(raw.size() - head_end));
		return 0;
	}

	int Chttp::do_help(void *p)
	{
		this->action_help(http_action, (int)HTTP_ACTION_COUNT);
		printf("\nexamples:\n");
		printf("  http get http://127.0.0.1:8080/ --include\n");
		printf("  http get https://example.com/ --insecure\n");
		printf("  http post http://127.0.0.1:8080/echo hello --content-type text/plain\n");
		printf("  http serve . --port 8080 --once\n");
		return 0;
	}

	static int http_cli_int(const string &s, int min_value, int max_value, int *out)
	{
		long long v;

		if (!CnetUtil::parse_int(s, &v, min_value, max_value)) return -1;
		*out = (int)v;
		return 0;
	}

	int Chttp::set_action_parameter(int argc, char *argv[])
	{
		int i;
		int positional = 0;
		int body_seen = 0;

		this->s_url.clear();
		this->s_method.clear();
		this->s_body.clear();
		this->s_content_type = "application/x-www-form-urlencoded";
		this->s_output.clear();
		this->s_user.clear();
		this->s_bind.clear();
		this->s_doc_root.clear();
		this->s_parse_file.clear();
		this->v_headers.clear();
		this->timeout_ms = HTTP_DEFAULT_TIMEOUT;
		this->max_redirects = HTTP_MAX_REDIRECTS;
		this->insecure = 0;
		this->include_headers = 0;
		this->fail_on_status = 0;
		this->once = 0;
		this->verbose = 0;
		this->port = 8080;
		this->print_help = 0;

		if (argc < 3 && this->action != (ACTION_T)HttpAtcion::help)
		{
			this->action_help(http_action, (int)HTTP_ACTION_COUNT);
			return -1;
		}

		for (i = 2; i < argc; i++)
		{
			string arg = argv[i];

			if (arg.size() > 2 && arg[0] == '-' && arg[1] == '-')
			{
				string name = arg.substr(2);
				string value;
				bool needs_value = (name != "insecure" && name != "include" &&
					name != "fail" && name != "once" && name != "verbose" && name != "help");

				if (needs_value)
				{
					if (i + 1 >= argc)
					{
						fprintf(stderr, "error: %s needs a value\n", arg.c_str());
						return -1;
					}
					value = argv[++i];
				}
				if (name == "header")
				{
					size_t colon = value.find(':');
					if (colon == string::npos ||
						0 != ChttpMessage::valid_header_name(value.substr(0, colon)) ||
						0 != ChttpMessage::valid_header_value(value.substr(colon + 1)))
					{
						fprintf(stderr, "error: invalid header (need 'Name: Value')\n");
						return -1;
					}
					this->v_headers.push_back(std::make_pair(value.substr(0, colon), value.substr(colon + 1)));
				}
				else if (name == "data") { this->s_body = value; body_seen = 1; }
				else if (name == "body-file")
				{
					if (0 != this->read_file(value, this->s_body, 64 * 1024 * 1024))
					{
						fprintf(stderr, "error: cannot read body file %s\n", value.c_str());
						return -1;
					}
					body_seen = 1;
				}
				else if (name == "output") this->s_output = value;
				else if (name == "content-type") this->s_content_type = value;
				else if (name == "user") this->s_user = value;
				else if (name == "method") this->s_method = CnetUtil::upper(value);
				else if (name == "bind") this->s_bind = value;
				else if (name == "timeout")
				{
					if (0 != http_cli_int(value, 1, 3600000, &this->timeout_ms))
					{
						fprintf(stderr, "error: invalid timeout\n");
						return -1;
					}
				}
				else if (name == "max-redirects")
				{
					if (0 != http_cli_int(value, 0, 20, &this->max_redirects))
					{
						fprintf(stderr, "error: invalid max-redirects\n");
						return -1;
					}
				}
				else if (name == "port")
				{
					if (0 != http_cli_int(value, 0, 65535, &this->port))
					{
						fprintf(stderr, "error: invalid port\n");
						return -1;
					}
				}
				else if (name == "insecure") this->insecure = 1;
				else if (name == "include") this->include_headers = 1;
				else if (name == "fail") this->fail_on_status = 1;
				else if (name == "once") this->once = 1;
				else if (name == "verbose") this->verbose = 1;
				else if (name == "help") { this->print_help = 1; }
				else
				{
					fprintf(stderr, "error: unknown option: %s\n", arg.c_str());
					return -1;
				}
				continue;
			}

			if (this->action == (ACTION_T)HttpAtcion::serve)
			{
				if (positional == 0) this->s_doc_root = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)HttpAtcion::request)
			{
				if (positional == 0) this->s_method = CnetUtil::upper(arg);
				else if (positional == 1) this->s_url = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)HttpAtcion::parse)
			{
				if (positional == 0) this->s_parse_file = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action == (ACTION_T)HttpAtcion::post ||
				this->action == (ACTION_T)HttpAtcion::put)
			{
				if (positional == 0) this->s_url = arg;
				else if (positional == 1 && !body_seen) { this->s_body = arg; body_seen = 1; }
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			else if (this->action != (ACTION_T)HttpAtcion::help)
			{
				if (positional == 0) this->s_url = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			}
			positional++;
		}

		if (this->action == (ACTION_T)HttpAtcion::help) return 0;
		if (this->action == (ACTION_T)HttpAtcion::serve)
		{
			return 0;
		}
		if (this->action == (ACTION_T)HttpAtcion::parse)
		{
			if (this->s_parse_file.empty())
			{
				this->action_help(http_action, (int)HTTP_ACTION_COUNT);
				return -1;
			}
			return 0;
		}
		if (this->action == (ACTION_T)HttpAtcion::request)
		{
			if (this->s_method.empty() || this->s_url.empty())
			{
				this->action_help(http_action, (int)HTTP_ACTION_COUNT);
				return -1;
			}
		}
		else if (this->s_url.empty())
		{
			this->action_help(http_action, (int)HTTP_ACTION_COUNT);
			return -1;
		}
		if ((this->action == (ACTION_T)HttpAtcion::post ||
			this->action == (ACTION_T)HttpAtcion::put) && !body_seen)
		{
			this->action_help(http_action, (int)HTTP_ACTION_COUNT);
			return -1;
		}
		return 0;
	}

	int Chttp::do_action(void *a)
	{
		if (this->print_help)
		{
			this->set_main_ret(this->do_help());
			return 0;
		}
		if (this->action == (ACTION_T)HttpAtcion::get) { this->set_main_ret(this->do_get()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::head) { this->set_main_ret(this->do_head()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::post) { this->set_main_ret(this->do_post()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::put) { this->set_main_ret(this->do_put()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::_delete) { this->set_main_ret(this->do_delete()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::request) { this->set_main_ret(this->do_request()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::serve) { this->set_main_ret(this->do_serve()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::parse) { this->set_main_ret(this->do_parse()); return 0; }
		if (this->action == (ACTION_T)HttpAtcion::help) { this->set_main_ret(this->do_help()); return 0; }
		return 0;
	}

	int Chttp::deal_cmd(int argc, char *argv[])
	{
#if WINDOWS_OS
		_setmode(_fileno(stdout), _O_BINARY);
#endif
		if (argc < 2)
		{
			this->action_help(http_action, (int)HTTP_ACTION_COUNT);
			return -1;
		}
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		if (this->get_cmd(argc, argv, (char *)"silent") > 0) this->silent = 1;
		this->action = this->get_action(http_action, (int)HTTP_ACTION_COUNT, argv[1]);
		if (this->action == 0)
		{
			fprintf(stderr, "error: unknown action: %s\n", argv[1]);
			this->action_help(http_action, (int)HTTP_ACTION_COUNT);
			return -1;
		}
		if (0 != this->set_action_parameter(argc, argv)) return -1;
		this->do_action();
		return (this->main_return_value == 0) ? 0 : -1;
	}

} // namespace n_http

REGISTER_OBJECT_CLASS(Chttp)

#ifndef HTTP_TEST
#define HTTP_TEST 0//1
#endif

#if HTTP_TEST
int main(int argc, char *argv[])
{
	Chttp http;
	int ret;

	http.deal_cmd(argc, argv);
	ret = http.main_return_value;
	return ret < 0 ? 1 : ret;
}
#endif
