#include "uri.h"
#include "uri_action.i"
#include "uri_codec.h"
#include "uri_query.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#if WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#endif

namespace n_uri {

	static char uri_lower(char c)
	{
		if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 'a');
		return c;
	}

	static string uri_to_lower(const string &s)
	{
		string out(s);
		size_t i;

		for (i = 0; i < out.size(); i++) out[i] = uri_lower(out[i]);
		return out;
	}

	static bool uri_starts(const string &s, const char *prefix)
	{
		size_t n = strlen(prefix);
		return s.size() >= n && 0 == s.compare(0, n, prefix);
	}

	Curi::Curi()
	{
		this->my_init();
	}

	int Curi::my_init(void *p)
	{
		this->name = "Curi";
		this->alias = "uri";
		this->form = 0;
		this->print_help = 0;
		this->q_set = 0;
		this->f_set = 0;
		this->clear_all();
		return 0;
	}

	size_t Curi::my_size()
	{
		return sizeof(Curi);
	}

	int Curi::clear_all()
	{
		this->s_uri.clear();
		this->scheme.clear();
		this->userinfo.clear();
		this->host.clear();
		this->port.clear();
		this->path.clear();
		this->query.clear();
		this->fragment.clear();
		this->has_scheme = false;
		this->has_authority = false;
		this->has_userinfo = false;
		this->has_port = false;
		this->has_query = false;
		this->has_fragment = false;
		this->valid = true;
		this->error.clear();
		return 0;
	}

	bool Curi::is_scheme(const string &s)
	{
		size_t i;

		if (s.empty()) return false;
		if (!isalpha((unsigned char)s[0])) return false;
		for (i = 1; i < s.size(); i++)
		{
			unsigned char c = (unsigned char)s[i];
			if (!(isalnum(c) || c == '+' || c == '-' || c == '.')) return false;
		}
		return true;
	}

	int Curi::parse(const string &text)
	{
		string rest = text;
		size_t cut;
		size_t i;

		this->clear_all();
		this->s_uri = text;

		// RFC 3986 permits only printable US-ASCII; record the first control
		// byte but keep parsing so the caller can still show the components.
		for (i = 0; i < text.size(); i++)
		{
			unsigned char c = (unsigned char)text[i];
			if (c == 0 || c < 0x20 || c == 0x7F)
			{
				this->valid = false;
				if (this->error.empty())
				{
					char buf[80];
					snprintf(buf, sizeof(buf), "control character 0x%02X at offset %lu",
						(unsigned int)c, (unsigned long)i);
					this->error = buf;
				}
			}
		}

		// Fragment first: '#' ends the query and path.
		cut = rest.find('#');
		if (cut != string::npos)
		{
			this->fragment = rest.substr(cut + 1);
			this->has_fragment = true;
			rest.erase(cut);
		}

		// Query: '?' ends the authority and path.
		cut = rest.find('?');
		if (cut != string::npos)
		{
			this->query = rest.substr(cut + 1);
			this->has_query = true;
			rest.erase(cut);
		}

		// Scheme: ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":".  A colon in
		// the first path segment only forms a scheme when the prefix is valid.
		cut = rest.find(':');
		if (cut != string::npos && Curi::is_scheme(rest.substr(0, cut)))
		{
			this->scheme = rest.substr(0, cut);
			this->has_scheme = true;
			rest.erase(0, cut + 1);
		}

		// Authority: only when the hier-part begins with "//".
		if (uri_starts(rest, "//"))
		{
			string auth;
			string hostport;
			size_t at;
			size_t slash;

			this->has_authority = true;
			rest.erase(0, 2);
			slash = rest.find('/');
			auth = (slash == string::npos) ? rest : rest.substr(0, slash);
			rest.erase(0, (slash == string::npos) ? rest.size() : slash);

			at = auth.rfind('@');
			if (at != string::npos)
			{
				this->userinfo = auth.substr(0, at);
				this->has_userinfo = true;
				hostport = auth.substr(at + 1);
			}
			else
			{
				hostport = auth;
			}

			if (!hostport.empty() && hostport[0] == '[')
			{
				size_t close = hostport.find(']');
				if (close == string::npos)
				{
					this->valid = false;
					if (this->error.empty()) this->error = "unterminated IP-literal";
					this->host = hostport;
				}
				else
				{
					this->host = hostport.substr(0, close + 1);
					if (close + 1 < hostport.size())
					{
						if (hostport[close + 1] != ':')
						{
							this->valid = false;
							if (this->error.empty()) this->error = "characters after IP-literal host";
						}
						else
						{
							this->port = hostport.substr(close + 2);
							this->has_port = true;
						}
					}
				}
			}
			else
			{
				size_t colon = hostport.rfind(':');
				if (colon != string::npos)
				{
					if (hostport.find(':') != colon)
					{
						this->valid = false;
						if (this->error.empty()) this->error = "colon in unbracketed host";
					}
					this->host = hostport.substr(0, colon);
					this->port = hostport.substr(colon + 1);
					this->has_port = true;
				}
				else
				{
					this->host = hostport;
				}
			}

			if (this->has_userinfo && !this->userinfo.empty())
			{
				if (0 != CuriCodec::validate(this->userinfo, UriPart::userinfo, &this->error))
				{
					this->valid = false;
				}
			}
			if (!this->host.empty())
			{
				if (this->host[0] == '[')
				{
					string inner = this->host.substr(1, this->host.size() - 2);
					size_t k;
					if (inner.empty())
					{
						this->valid = false;
						if (this->error.empty()) this->error = "empty IP-literal";
					}
					for (k = 0; k < inner.size(); k++)
					{
						unsigned char c = (unsigned char)inner[k];
						if (!(isxdigit(c) || c == ':' || c == '.' || c == 'v' || c == 'V' ||
							CuriCodec::is_unreserved(c) || CuriCodec::is_sub_delim(c) || c == '%'))
						{
							this->valid = false;
							if (this->error.empty()) this->error = "illegal character in IP-literal";
							break;
						}
					}
				}
				else if (0 != CuriCodec::validate(this->host, UriPart::host, &this->error))
				{
					this->valid = false;
				}
			}
			if (this->has_port && !this->port.empty())
			{
				size_t k;
				unsigned long value = 0;

				for (k = 0; k < this->port.size(); k++)
				{
					if (!isdigit((unsigned char)this->port[k]))
					{
						this->valid = false;
						if (this->error.empty()) this->error = "non-digit port";
						break;
					}
					value = value * 10 + (unsigned long)(this->port[k] - '0');
					if (value > 65535)
					{
						this->valid = false;
						if (this->error.empty()) this->error = "port out of range";
						break;
					}
				}
			}
		}

		this->path = rest;
		if (!this->path.empty() &&
			0 != CuriCodec::validate(this->path, UriPart::path, &this->error))
		{
			this->valid = false;
		}
		if (this->has_query && !this->query.empty() &&
			0 != CuriCodec::validate(this->query, UriPart::query, &this->error))
		{
			this->valid = false;
		}
		if (this->has_fragment && !this->fragment.empty() &&
			0 != CuriCodec::validate(this->fragment, UriPart::fragment, &this->error))
		{
			this->valid = false;
		}

		// Structural errors are reported as a parse failure; character-level
		// violations keep valid=false but still return the components.
		if (!this->error.empty() && this->error.find("malformed percent") != string::npos)
		{
			return -1;
		}
		return 0;
	}

	int Curi::parse(const char *text)
	{
		if (!text) return -1;
		return this->parse(string(text));
	}

	string Curi::authority() const
	{
		string out;

		if (this->has_userinfo)
		{
			out += this->userinfo;
			out.push_back('@');
		}
		out += this->host;
		if (this->has_port)
		{
			out.push_back(':');
			out += this->port;
		}
		return out;
	}

	string Curi::build() const
	{
		string out;

		if (this->has_scheme)
		{
			out += this->scheme;
			out.push_back(':');
		}
		if (this->has_authority)
		{
			out += "//";
			out += this->authority();
		}
		out += this->path;
		if (this->has_query)
		{
			out.push_back('?');
			out += this->query;
		}
		if (this->has_fragment)
		{
			out.push_back('#');
			out += this->fragment;
		}
		return out;
	}

	string Curi::host_name() const
	{
		if (this->host.size() >= 2 && this->host[0] == '[' && this->host[this->host.size() - 1] == ']')
		{
			return this->host.substr(1, this->host.size() - 2);
		}
		return this->host;
	}

	int Curi::default_port() const
	{
		string s = uri_to_lower(this->scheme);

		if (s == "http" || s == "ws") return 80;
		if (s == "https" || s == "wss") return 443;
		if (s == "ftp") return 21;
		if (s == "ftps") return 990;
		if (s == "smtp") return 25;
		if (s == "smtps") return 465;
		if (s == "ssh") return 22;
		if (s == "telnet") return 23;
		if (s == "ldap") return 389;
		return 0;
	}

	bool Curi::is_absolute() const
	{
		return this->has_scheme;
	}

	bool Curi::same_origin(const Curi &other) const
	{
		int p1 = this->has_port && !this->port.empty() ? atoi(this->port.c_str()) : this->default_port();
		int p2 = other.has_port && !other.port.empty() ? atoi(other.port.c_str()) : other.default_port();

		return uri_to_lower(this->scheme) == uri_to_lower(other.scheme) &&
			uri_to_lower(this->host_name()) == uri_to_lower(other.host_name()) &&
			p1 == p2;
	}

	string Curi::remove_dot_segments(const string &path)
	{
		string input = path;
		string output;

		while (!input.empty())
		{
			if (uri_starts(input, "../"))
			{
				input.erase(0, 3);
			}
			else if (uri_starts(input, "./"))
			{
				input.erase(0, 2);
			}
			else if (uri_starts(input, "/./"))
			{
				input.replace(0, 3, "/");
			}
			else if (input == "/.")
			{
				input = "/";
			}
			else if (uri_starts(input, "/../"))
			{
				input.replace(0, 4, "/");
				size_t slash = output.rfind('/');
				if (slash == string::npos) output.clear();
				else output.erase(slash);
			}
			else if (input == "/..")
			{
				input = "/";
				size_t slash = output.rfind('/');
				if (slash == string::npos) output.clear();
				else output.erase(slash);
			}
			else if (input == "." || input == "..")
			{
				input.clear();
			}
			else
			{
				size_t next;
				if (input[0] == '/') next = input.find('/', 1);
				else next = input.find('/');
				if (next == string::npos)
				{
					output += input;
					input.clear();
				}
				else
				{
					output += input.substr(0, next);
					input.erase(0, next);
				}
			}
		}
		return output;
	}

	string Curi::merge_paths(const Curi &base, const string &ref_path)
	{
		if (base.has_authority && base.path.empty())
		{
			return "/" + ref_path;
		}
		size_t slash = base.path.rfind('/');
		if (slash == string::npos) return ref_path;
		return base.path.substr(0, slash + 1) + ref_path;
	}

	int Curi::normalize()
	{
		string err;

		if (!this->valid) return -1;

		this->scheme = uri_to_lower(this->scheme);
		if (this->has_authority)
		{
			if (0 != CuriCodec::normalize_percent(this->userinfo, &err) ||
				0 != CuriCodec::normalize_percent(this->host, &err))
			{
				this->error = err;
				return -1;
			}
			this->host = uri_to_lower(this->host);
		}

		// Remove dot segments on the raw path BEFORE decoding %2E.  Encoded
		// dots are data, not traversal syntax (RFC 3986 section 6.2.2.2/6.2.2.3).
		if (this->has_authority || (!this->path.empty() && this->path[0] == '/'))
		{
			this->path = Curi::remove_dot_segments(this->path);
		}
		if (0 != CuriCodec::normalize_percent(this->path, &err, true) ||
			0 != CuriCodec::normalize_percent(this->query, &err) ||
			0 != CuriCodec::normalize_percent(this->fragment, &err))
		{
			this->error = err;
			return -1;
		}

		// Scheme-based normalization (RFC 3986 section 6.2.3): an empty path
		// with an authority is "/" for the hierarchical schemes we implement.
		string s = uri_to_lower(this->scheme);
		if (this->has_authority && this->path.empty() &&
			(s == "http" || s == "https" || s == "ftp" || s == "ftps" ||
			 s == "smtp" || s == "smtps" || s == "ws" || s == "wss"))
		{
			this->path = "/";
		}

		if (this->has_port)
		{
			int def = this->default_port();
			if (this->port.empty() || (def > 0 && atoi(this->port.c_str()) == def))
			{
				this->has_port = false;
				this->port.clear();
			}
		}

		this->valid = true;
		this->error.clear();
		this->s_uri = this->build();
		return 0;
	}

	int Curi::resolve(const Curi &base, const Curi &ref, Curi &out) const
	{
		Curi t;

		t.clear_all();
		if (ref.has_scheme)
		{
			t = ref;
			t.path = Curi::remove_dot_segments(ref.path);
		}
		else
		{
			t = base;
			t.has_scheme = base.has_scheme;
			t.scheme = base.scheme;
			if (ref.has_authority)
			{
				t.has_authority = true;
				t.has_userinfo = ref.has_userinfo;
				t.userinfo = ref.userinfo;
				t.host = ref.host;
				t.has_port = ref.has_port;
				t.port = ref.port;
				t.path = Curi::remove_dot_segments(ref.path);
				t.has_query = ref.has_query;
				t.query = ref.query;
			}
			else
			{
				t.has_authority = base.has_authority;
				t.has_userinfo = base.has_userinfo;
				t.userinfo = base.userinfo;
				t.host = base.host;
				t.has_port = base.has_port;
				t.port = base.port;
				if (ref.path.empty())
				{
					t.path = base.path;
					if (ref.has_query)
					{
						t.has_query = true;
						t.query = ref.query;
					}
					else
					{
						t.has_query = base.has_query;
						t.query = base.query;
					}
				}
				else
				{
					if (ref.path[0] == '/')
					{
						t.path = Curi::remove_dot_segments(ref.path);
					}
					else
					{
						t.path = Curi::remove_dot_segments(
							Curi::merge_paths(base, ref.path));
					}
					t.has_query = ref.has_query;
					t.query = ref.query;
				}
			}
		}
		t.has_fragment = ref.has_fragment;
		t.fragment = ref.fragment;
		t.valid = base.valid && ref.valid;
		if (!t.valid)
		{
			t.error = !base.error.empty() ? base.error : ref.error;
		}
		t.s_uri = t.build();
		out = t;
		return t.valid ? 0 : -1;
	}

	static void uri_print_kv(const char *key, const string &value)
	{
		printf("%s=%s\n", key, value.c_str());
	}

	int Curi::do_parse(void *p)
	{
		int ret = this->parse(this->s_text);

		uri_print_kv("uri", this->s_uri);
		uri_print_kv("valid", this->valid ? "1" : "0");
		if (!this->error.empty()) uri_print_kv("error", this->error);
		uri_print_kv("scheme", this->scheme);
		uri_print_kv("authority", this->authority());
		uri_print_kv("userinfo", this->userinfo);
		uri_print_kv("host", this->host);
		uri_print_kv("port", this->port);
		uri_print_kv("path", this->path);
		uri_print_kv("query", this->query);
		uri_print_kv("fragment", this->fragment);
		printf("has_scheme=%d\n", this->has_scheme ? 1 : 0);
		printf("has_authority=%d\n", this->has_authority ? 1 : 0);
		printf("has_userinfo=%d\n", this->has_userinfo ? 1 : 0);
		printf("has_port=%d\n", this->has_port ? 1 : 0);
		printf("has_query=%d\n", this->has_query ? 1 : 0);
		printf("has_fragment=%d\n", this->has_fragment ? 1 : 0);
		return (ret == 0 && this->valid) ? 0 : -1;
	}

	int Curi::do_build(void *p)
	{
		Curi c;

		c.has_scheme = !this->s_out_scheme.empty();
		c.scheme = this->s_out_scheme;
		c.has_authority = !this->s_out_host.empty() || !this->s_out_userinfo.empty() ||
			!this->s_out_port.empty();
		c.has_userinfo = !this->s_out_userinfo.empty();
		c.userinfo = this->s_out_userinfo;
		c.host = this->s_out_host;
		c.has_port = !this->s_out_port.empty();
		c.port = this->s_out_port;
		c.path = this->s_out_path;
		c.has_query = this->q_set != 0;
		c.query = this->s_out_query;
		c.has_fragment = this->f_set != 0;
		c.fragment = this->s_out_fragment;
		c.s_uri = c.build();
		if (c.has_scheme && !Curi::is_scheme(c.scheme))
		{
			fprintf(stderr, "error: invalid scheme\n");
			return -1;
		}
		if (c.has_port && !c.port.empty())
		{
			size_t i;
			unsigned long v = 0;
			for (i = 0; i < c.port.size(); i++)
			{
				if (!isdigit((unsigned char)c.port[i])) { fprintf(stderr, "error: invalid port\n"); return -1; }
				v = v * 10 + (unsigned long)(c.port[i] - '0');
				if (v > 65535) { fprintf(stderr, "error: port out of range\n"); return -1; }
			}
		}
		uri_print_kv("uri", c.s_uri);
		return 0;
	}

	int Curi::do_resolve(void *p)
	{
		Curi base;
		Curi ref;
		Curi out;

		if (0 != base.parse(this->s_base) || !base.valid)
		{
			fprintf(stderr, "error: invalid base: %s\n", base.error.c_str());
			return -1;
		}
		if (0 != ref.parse(this->s_ref) || !ref.valid)
		{
			fprintf(stderr, "error: invalid reference: %s\n", ref.error.c_str());
			return -1;
		}
		if (0 != this->resolve(base, ref, out))
		{
			fprintf(stderr, "error: resolution failed\n");
			return -1;
		}
		uri_print_kv("uri", out.s_uri);
		return 0;
	}

	int Curi::do_normalize(void *p)
	{
		if (0 != this->parse(this->s_text) || !this->valid)
		{
			fprintf(stderr, "error: invalid uri: %s\n", this->error.c_str());
			return -1;
		}
		if (0 != this->normalize())
		{
			fprintf(stderr, "error: normalize failed: %s\n", this->error.c_str());
			return -1;
		}
		uri_print_kv("uri", this->s_uri);
		return 0;
	}

	int Curi::do_encode(void *p)
	{
		UriPart part = CuriCodec::part_from_name(this->s_part);
		bool plus = this->form != 0 && (part == UriPart::query || part == UriPart::form);

		if (part == UriPart::form) plus = true;
		uri_print_kv("text", CuriCodec::encode(this->s_text, part, plus, false));
		return 0;
	}

	int Curi::do_decode(void *p)
	{
		string out;
		string err;

		if (0 != CuriCodec::decode(this->s_text, out, this->form != 0, &err))
		{
			fprintf(stderr, "error: %s\n", err.c_str());
			return -1;
		}
		fwrite(out.data(), 1, out.size(), stdout);
		fputc('\n', stdout);
		return 0;
	}

	int Curi::do_query(void *p)
	{
		CuriQuery coder;
		std::vector<std::pair<string, string> > pairs;
		size_t i;

		if (0 != this->parse(this->s_text) || !this->valid)
		{
			fprintf(stderr, "error: invalid uri: %s\n", this->error.c_str());
			return -1;
		}
		if (this->has_query && 0 != coder.parse(this->query, pairs, this->form != 0, nullptr))
		{
			fprintf(stderr, "error: malformed query\n");
			return -1;
		}
		if (this->s_key.empty())
		{
			for (i = 0; i < pairs.size(); i++)
			{
				printf("%s=%s\n", pairs[i].first.c_str(), pairs[i].second.c_str());
			}
			return 0;
		}
		for (i = 0; i < pairs.size(); i++)
		{
			if (pairs[i].first == this->s_key)
			{
				printf("%s\n", pairs[i].second.c_str());
				return 0;
			}
		}
		fprintf(stderr, "error: key not found: %s\n", this->s_key.c_str());
		return -1;
	}

	int Curi::do_valid(void *p)
	{
		int ret = this->parse(this->s_text);

		if (ret == 0 && this->valid)
		{
			printf("valid=1\n");
			return 0;
		}
		printf("valid=0\n");
		if (!this->error.empty()) uri_print_kv("error", this->error);
		return -1;
	}

	int Curi::do_help(void *p)
	{
		this->action_help(uri_action, (int)URI_ACTION_COUNT);
		printf("\nexamples:\n");
		printf("  uri parse 'http://user:pass@example.com:8080/a/b?x=1#f'\n");
		printf("  uri resolve 'http://a/b/c/d;p?q' '../g'\n");
		printf("  uri normalize 'HTTP://EXAMPLE.COM:80/a/./b/../c/%%7euser'\n");
		printf("  uri encode 'a b/c' --component query\n");
		printf("  uri query 'http://h/?a=1&b=2' b\n");
		return 0;
	}

	static int uri_parse_port(const char *s, int *out)
	{
		char *end = nullptr;
		long v;

		if (!s || !*s || !out) return -1;
		v = strtol(s, &end, 10);
		if (!end || *end != '\0' || v < 0 || v > 65535) return -1;
		*out = (int)v;
		return 0;
	}

	int Curi::set_action_parameter(int argc, char *argv[])
	{
		int i;
		int positional = 0;
		int base_seen = 0;
		int ref_seen = 0;
		int text_seen = 0;

		this->s_text.clear();
		this->s_base.clear();
		this->s_ref.clear();
		this->s_key.clear();
		this->s_part = "path";
		this->s_out_scheme.clear();
		this->s_out_userinfo.clear();
		this->s_out_host.clear();
		this->s_out_port.clear();
		this->s_out_path.clear();
		this->s_out_query.clear();
		this->s_out_fragment.clear();
		this->form = 0;
		this->q_set = 0;
		this->f_set = 0;

		if (argc < 3)
		{
			this->action_help(uri_action, (int)URI_ACTION_COUNT);
			return -1;
		}

		for (i = 2; i < argc; i++)
		{
			string arg = argv[i];

			if (arg.size() > 2 && arg[0] == '-' && arg[1] == '-')
			{
				string name = arg.substr(2);
				string value;
				bool needs_value = (name != "form" && name != "help");

				if (needs_value)
				{
					if (i + 1 >= argc)
					{
						fprintf(stderr, "error: %s needs a value\n", arg.c_str());
						return -1;
					}
					value = argv[++i];
				}
				if (name == "component") this->s_part = value;
				else if (name == "form") this->form = 1;
				else if (name == "scheme") this->s_out_scheme = value;
				else if (name == "userinfo") this->s_out_userinfo = value;
				else if (name == "host") this->s_out_host = value;
				else if (name == "port") this->s_out_port = value;
				else if (name == "path") this->s_out_path = value;
				else if (name == "query") { this->s_out_query = value; this->q_set = 1; }
				else if (name == "fragment") { this->s_out_fragment = value; this->f_set = 1; }
				else if (name == "help") this->print_help = 1;
				else
				{
					fprintf(stderr, "error: unknown option: %s\n", arg.c_str());
					return -1;
				}
				continue;
			}

			if (this->action == (ACTION_T)UriAtcion::resolve)
			{
				if (positional == 0) { this->s_base = arg; base_seen = 1; }
				else if (positional == 1) { this->s_ref = arg; ref_seen = 1; }
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
				positional++;
				continue;
			}
			if (this->action == (ACTION_T)UriAtcion::query)
			{
				if (positional == 0) { this->s_text = arg; text_seen = 1; }
				else if (positional == 1) this->s_key = arg;
				else { fprintf(stderr, "error: too many arguments\n"); return -1; }
				positional++;
				continue;
			}
			if (this->action == (ACTION_T)UriAtcion::build)
			{
				fprintf(stderr, "error: build takes options only\n");
				return -1;
			}
			if (positional == 0) { this->s_text = arg; text_seen = 1; }
			else { fprintf(stderr, "error: too many arguments\n"); return -1; }
			positional++;
		}

		if (this->action == (ACTION_T)UriAtcion::resolve)
		{
			if (!base_seen || !ref_seen)
			{
				this->action_help(uri_action, (int)URI_ACTION_COUNT);
				return -1;
			}
		}
		else if (this->action == (ACTION_T)UriAtcion::build)
		{
			if (this->s_out_scheme.empty() && this->s_out_host.empty() &&
				this->s_out_path.empty() && this->s_out_query.empty() &&
				this->s_out_fragment.empty())
			{
				this->action_help(uri_action, (int)URI_ACTION_COUNT);
				return -1;
			}
			if (!this->s_out_port.empty())
			{
				int port;
				if (0 != uri_parse_port(this->s_out_port.c_str(), &port))
				{
					fprintf(stderr, "error: invalid port: %s\n", this->s_out_port.c_str());
					return -1;
				}
			}
		}
		else if (!text_seen && this->action != (ACTION_T)UriAtcion::help)
		{
			this->action_help(uri_action, (int)URI_ACTION_COUNT);
			return -1;
		}
		if (this->s_part != "generic" && this->s_part != "path" && this->s_part != "query" &&
			this->s_part != "fragment" && this->s_part != "userinfo" &&
			this->s_part != "host" && this->s_part != "form")
		{
			fprintf(stderr, "error: unknown component: %s\n", this->s_part.c_str());
			return -1;
		}
		return 0;
	}

	int Curi::do_action(void *a)
	{
		if (this->print_help)
		{
			this->set_main_ret(this->do_help());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::parse)
		{
			this->set_main_ret(this->do_parse());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::build)
		{
			this->set_main_ret(this->do_build());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::resolve)
		{
			this->set_main_ret(this->do_resolve());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::normalize)
		{
			this->set_main_ret(this->do_normalize());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::encode)
		{
			this->set_main_ret(this->do_encode());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::decode)
		{
			this->set_main_ret(this->do_decode());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::query)
		{
			this->set_main_ret(this->do_query());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::valid)
		{
			this->set_main_ret(this->do_valid());
			return 0;
		}
		if (this->action == (ACTION_T)UriAtcion::help || this->print_help)
		{
			this->set_main_ret(this->do_help());
			return 0;
		}
		return 0;
	}

	int Curi::deal_cmd(int argc, char *argv[])
	{
#if WINDOWS_OS
		_setmode(_fileno(stdout), _O_BINARY);
#endif
		if (argc < 2)
		{
			this->action_help(uri_action, (int)URI_ACTION_COUNT);
			return -1;
		}
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		if (this->get_cmd(argc, argv, (char *)"silent") > 0) this->silent = 1;
		this->action = this->get_action(uri_action, (int)URI_ACTION_COUNT, argv[1]);
		if (this->action == 0)
		{
			fprintf(stderr, "error: unknown action: %s\n", argv[1]);
			this->action_help(uri_action, (int)URI_ACTION_COUNT);
			return -1;
		}
		if (0 != this->set_action_parameter(argc, argv)) return -1;
		this->do_action();
		return (this->main_return_value == 0) ? 0 : -1;
	}

} // namespace n_uri

REGISTER_OBJECT_CLASS(Curi)

#ifndef URI_TEST
#define URI_TEST 0//1
#endif

#if URI_TEST
int main(int argc, char *argv[])
{
	Curi uri;
	int ret;

	uri.deal_cmd(argc, argv);
	ret = uri.main_return_value;
	return ret < 0 ? 1 : ret;
}
#endif
