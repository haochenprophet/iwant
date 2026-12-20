#include "http_client.h"
#include "http_def.h"
#include "http_parser.h"
#include "socket/socket_stream.h"
#include "socket/socket_util.h"
#include "uri/uri.h"
#include "uri/uri_codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace n_http {

	ChttpClient::ChttpClient()
	{
		this->my_init();
	}

	int ChttpClient::my_init(void *p)
	{
		this->name = "ChttpClient";
		this->alias = "http_client";
		this->timeout_ms = HTTP_DEFAULT_TIMEOUT;
		this->max_redirects = HTTP_MAX_REDIRECTS;
		this->insecure = false;
		this->verbose = false;
		this->user_agent = HTTP_USER_AGENT;
		return 0;
	}

	size_t ChttpClient::my_size()
	{
		return sizeof(ChttpClient);
	}

	bool ChttpClient::has_name(const std::vector<std::pair<string, string> > &headers,
		const string &name)
	{
		string want = ChttpMessage::lower(name);
		size_t i;

		for (i = 0; i < headers.size(); i++)
		{
			if (ChttpMessage::lower(headers[i].first) == want) return true;
		}
		return false;
	}

	void ChttpClient::remove_name(std::vector<std::pair<string, string> > &headers,
		const string &name)
	{
		string want = ChttpMessage::lower(name);
		std::vector<std::pair<string, string> > kept;
		size_t i;

		for (i = 0; i < headers.size(); i++)
		{
			if (ChttpMessage::lower(headers[i].first) != want) kept.push_back(headers[i]);
		}
		headers.swap(kept);
	}

	int ChttpClient::fetch_once(const string &method, const string &url, const string &body,
		const std::vector<std::pair<string, string> > &headers,
		ChttpMessage &response, string *err)
	{
		Curi parsed;
		string scheme;
		int port;
		string host_header;
		ChttpMessage request;
		CnetStream io;
		ChttpParser parser;
		std::vector<std::pair<string, string> > out_headers;
		size_t i;

		response.clear_all();
		if (!ChttpMessage::is_token(method))
		{
			if (err) *err = "invalid HTTP method";
			return -1;
		}
		if (0 != parsed.parse(url) || !parsed.valid)
		{
			if (err) *err = "invalid URL: " + parsed.error;
			return -1;
		}
		scheme = ChttpMessage::lower(parsed.scheme);
		if (scheme != "http" && scheme != "https")
		{
			if (err) *err = "unsupported scheme: " + parsed.scheme;
			return -1;
		}
		if (parsed.host.empty())
		{
			if (err) *err = "URL has no host";
			return -1;
		}
		port = parsed.default_port();
		if (parsed.has_port && !parsed.port.empty())
		{
			port = atoi(parsed.port.c_str());
		}
		host_header = parsed.host;
		if (parsed.has_port && !parsed.port.empty() && port != parsed.default_port())
		{
			host_header += ":";
			host_header += parsed.port;
		}

		out_headers = headers;
		if (has_name(out_headers, "Transfer-Encoding"))
		{
			if (err) *err = "request Transfer-Encoding is not supported";
			return -1;
		}
		remove_name(out_headers, "Content-Length");
		if (!has_name(out_headers, "Host")) out_headers.push_back(std::make_pair("Host", host_header));
		if (!has_name(out_headers, "User-Agent")) out_headers.push_back(std::make_pair("User-Agent", this->user_agent));
		if (!has_name(out_headers, "Accept")) out_headers.push_back(std::make_pair("Accept", "*/*"));
		if (!has_name(out_headers, "Connection")) out_headers.push_back(std::make_pair("Connection", "close"));
		if (!body.empty() || method == "POST" || method == "PUT" || method == "PATCH")
		{
			out_headers.push_back(std::make_pair("Content-Length",
				CnetUtil::int_to_string((long long)body.size())));
		}
		if (!has_name(out_headers, "Authorization") && parsed.has_userinfo && !parsed.userinfo.empty())
		{
			string decoded;
			string user_pass;

			if (0 == CuriCodec::decode(parsed.userinfo, decoded, false, nullptr))
			{
				user_pass = decoded;
				out_headers.push_back(std::make_pair("Authorization",
					"Basic " + CnetUtil::base64_encode(user_pass)));
			}
		}

		request.type = (int)HttpMessageType::request;
		request.method = method;
		request.version = "HTTP/1.1";
		request.target = parsed.path.empty() ? "/" : parsed.path;
		if (parsed.has_query)
		{
			request.target += "?";
			request.target += parsed.query;
		}
		for (i = 0; i < out_headers.size(); i++)
		{
			if (0 != request.add_header(out_headers[i].first, out_headers[i].second))
			{
				if (err) *err = "invalid request header";
				return -1;
			}
		}
		request.body = body;

		if (0 != io.connect_tcp(parsed.host_name(), port, this->timeout_ms, err)) return -1;
		if (scheme == "https")
		{
			if (0 != io.start_tls(parsed.host_name(), !this->insecure, err)) return -1;
		}
		if (this->verbose)
		{
			fprintf(stderr, "> %s %s HTTP/1.1\n", method.c_str(), request.target.c_str());
		}
		if (0 != io.send_text(request.serialize_head(), err)) return -1;
		if (!body.empty() && 0 != io.send_text(body, err)) return -1;

		for (;;)
		{
			response.clear_all();
			if (0 != parser.read_message(io, response, method == "HEAD",
				HTTP_MAX_BODY_BYTES, err))
			{
				return -1;
			}
			if (response.status >= 100 && response.status < 200 && response.status != 101)
			{
				continue; // 100 Continue / 103 Early Hints
			}
			break;
		}
		if (this->verbose)
		{
			fprintf(stderr, "< %d %s bytes=%llu\n", response.status,
				response.reason.c_str(), (unsigned long long)response.body.size());
		}
		io.close();
		return 0;
	}

	int ChttpClient::fetch(const string &method, const string &url, const string &body,
		const std::vector<std::pair<string, string> > &headers,
		ChttpMessage &response, string *err)
	{
		string current_url = url;
		string current_method = method;
		string current_body = body;
		std::vector<std::pair<string, string> > current_headers = headers;
		int redirects = 0;
		int max_redirects = this->max_redirects;

		if (max_redirects < 0) max_redirects = 0;
		if (max_redirects > 20) max_redirects = 20;

		for (;;)
		{
			Curi base;
			Curi location;
			Curi target;
			string loc;
			bool cross;

			response.clear_all();
			if (0 != this->fetch_once(current_method, current_url, current_body,
				current_headers, response, err))
			{
				return -1;
			}
			if (response.status != 301 && response.status != 302 &&
				response.status != 303 && response.status != 307 && response.status != 308)
			{
				return 0;
			}
			loc = response.header("Location");
			if (loc.empty() || redirects >= max_redirects) return 0;
			if (0 != base.parse(current_url) || !base.valid)
			{
				if (err) *err = "cannot resolve redirect base";
				return -1;
			}
			if (0 != location.parse(loc) || !location.valid)
			{
				if (err) *err = "invalid Location header";
				return -1;
			}
			if (0 != base.resolve(base, location, target))
			{
				if (err) *err = "redirect resolution failed";
				return -1;
			}
			cross = !base.same_origin(target);
			if (cross)
			{
				remove_name(current_headers, "Authorization");
				remove_name(current_headers, "Cookie");
			}
			if (response.status == 303 && current_method != "HEAD")
			{
				current_method = "GET";
				current_body.clear();
				remove_name(current_headers, "Content-Type");
				remove_name(current_headers, "Content-Length");
			}
			else if ((response.status == 301 || response.status == 302) && current_method == "POST")
			{
				current_method = "GET";
				current_body.clear();
				remove_name(current_headers, "Content-Type");
				remove_name(current_headers, "Content-Length");
			}
			current_url = target.build();
			redirects++;
		}
	}

} // namespace n_http
