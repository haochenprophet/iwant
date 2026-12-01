#include "http_server.h"
#include "http_def.h"
#include "http_parser.h"
#include "socket/socket_util.h"
#include "uri/uri_codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

#if WINDOWS_OS
#include <sys/stat.h>
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace n_http {

	static bool http_is_regular_file(const string &path, long long *size)
	{
#if WINDOWS_OS
		struct _stat64 st;
		if (_stat64(path.c_str(), &st) != 0) return false;
		if ((st.st_mode & _S_IFREG) == 0) return false;
		if (size) *size = (long long)st.st_size;
#else
		struct stat st;
		if (stat(path.c_str(), &st) != 0) return false;
		if (!S_ISREG(st.st_mode)) return false;
		if (size) *size = (long long)st.st_size;
#endif
		return true;
	}

	static int http_read_file(const string &path, string &out, size_t max_size)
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

	ChttpServer::ChttpServer()
	{
		this->my_init();
	}

	int ChttpServer::my_init(void *p)
	{
		this->name = "ChttpServer";
		this->alias = "http_server";
		this->bind_host = "127.0.0.1";
		this->port = 8080;
		this->max_requests = 0;
		this->accept_timeout_ms = 30000;
		this->verbose = false;
		return 0;
	}

	size_t ChttpServer::my_size()
	{
		return sizeof(ChttpServer);
	}

	string ChttpServer::mime_type(const string &path)
	{
		size_t dot = path.rfind('.');
		string ext = (dot == string::npos) ? string() : CnetUtil::lower(path.substr(dot + 1));

		if (ext == "html" || ext == "htm") return "text/html; charset=utf-8";
		if (ext == "txt" || ext == "log") return "text/plain; charset=utf-8";
		if (ext == "css") return "text/css; charset=utf-8";
		if (ext == "js") return "application/javascript";
		if (ext == "json") return "application/json";
		if (ext == "xml") return "application/xml";
		if (ext == "png") return "image/png";
		if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
		if (ext == "gif") return "image/gif";
		if (ext == "svg") return "image/svg+xml";
		if (ext == "pdf") return "application/pdf";
		if (ext == "bin") return "application/octet-stream";
		return "application/octet-stream";
	}

	int ChttpServer::send_response(CnetStream &client, int status, const string &content_type,
		const string &body, bool head, bool chunked, string *err,
		const string &extra_headers)
	{
		ChttpMessage response;
		string head_text;
		size_t start = 0;

		response.type = (int)HttpMessageType::response;
		response.version = "HTTP/1.1";
		response.status = status;
		response.reason = ChttpMessage::status_reason(status);
		response.add_header("Date", ChttpMessage::date_now());
		response.add_header("Server", HTTP_SERVER_NAME);
		response.add_header("Connection", "close");
		if (!content_type.empty()) response.add_header("Content-Type", content_type);
		if (chunked)
		{
			response.add_header("Transfer-Encoding", "chunked");
		}
		else
		{
			response.add_header("Content-Length", CnetUtil::int_to_string((long long)body.size()));
		}
		while (start < extra_headers.size())
		{
			size_t nl = extra_headers.find("\r\n", start);
			string line = (nl == string::npos) ? extra_headers.substr(start) :
				extra_headers.substr(start, nl - start);
			size_t colon = line.find(':');
			if (colon != string::npos)
			{
				response.add_header(line.substr(0, colon), line.substr(colon + 1));
			}
			if (nl == string::npos) break;
			start = nl + 2;
		}
		head_text = response.serialize_head();
		if (0 != client.send_text(head_text, err)) return -1;
		if (head) return 0;
		if (chunked)
		{
			size_t off = 0;
			while (off < body.size())
			{
				size_t n = body.size() - off > 1024 ? 1024 : body.size() - off;
				char size_line[32];
				snprintf(size_line, sizeof(size_line), "%lX\r\n", (unsigned long)n);
				if (0 != client.send_text(size_line, err)) return -1;
				if (0 != client.send_all(body.data() + off, n, err)) return -1;
				if (0 != client.send_text("\r\n", err)) return -1;
				off += n;
			}
			return client.send_text("0\r\n\r\n", err);
		}
		if (!body.empty()) return client.send_all(body.data(), body.size(), err);
		return 0;
	}

	int ChttpServer::handle(CnetStream &client, const string &peer, string *err)
	{
		ChttpMessage request;
		ChttpParser parser;
		string target;
		string path;
		string method;

		if (0 != parser.read_message(client, request, false, 1024 * 1024, err))
		{
			string ignored;
			this->send_response(client, 400, "text/plain; charset=utf-8",
				"400 Bad Request\n", false, false, &ignored);
			return -1;
		}
		method = request.method;
		target = request.target;
		if (target.empty() || target[0] != '/')
		{
			this->send_response(client, 400, "text/plain; charset=utf-8",
				"400 Bad Request\n", method == "HEAD", false, err);
			return -1;
		}
		{
			size_t q = target.find('?');
			path = (q == string::npos) ? target : target.substr(0, q);
		}
		if (this->verbose)
		{
			fprintf(stderr, "serve peer=%s %s %s\n", peer.c_str(), method.c_str(), target.c_str());
		}
		if (method != "GET" && method != "HEAD" && method != "POST")
		{
			this->send_response(client, 405, "text/plain; charset=utf-8",
				"405 Method Not Allowed\n", method == "HEAD", false, err,
				"Allow: GET, HEAD, POST\r\n");
			return 0;
		}
		if (target.compare(0, 8, "/status/") == 0 && method != "POST")
		{
			int code = atoi(target.substr(8).c_str());
			string body;
			char buf[64];
			if (code < 100 || code > 599)
			{
				this->send_response(client, 400, "text/plain; charset=utf-8",
					"bad status\n", method == "HEAD", false, err);
				return 0;
			}
			snprintf(buf, sizeof(buf), "status %d\n", code);
			body = buf;
			this->send_response(client, code, "text/plain; charset=utf-8", body,
				method == "HEAD", false, err);
			return 0;
		}
		if (target.compare(0, 10, "/redirect?") == 0 && method != "POST")
		{
			string query = target.substr(10);
			string to;
			size_t at = query.find("to=");
			if (at != string::npos)
			{
				to = query.substr(at + 3);
				size_t amp = to.find('&');
				if (amp != string::npos) to.erase(amp);
				to = CnetUtil::url_decode_plus(to);
			}
			if (to.empty() || to.find('\r') != string::npos || to.find('\n') != string::npos)
			{
				this->send_response(client, 400, "text/plain; charset=utf-8",
					"bad redirect\n", method == "HEAD", false, err);
				return 0;
			}
			this->send_response(client, 302, "text/plain; charset=utf-8", "",
				method == "HEAD", false, err, "Location: " + to + "\r\n");
			return 0;
		}
		if (path == "/echo")
		{
			this->send_response(client, 200, "text/plain; charset=utf-8", request.body,
				method == "HEAD", false, err);
			return 0;
		}
		if (path == "/chunked")
		{
			string body = "alpha\nbeta\ngamma\n";
			this->send_response(client, 200, "text/plain; charset=utf-8", body,
				method == "HEAD", true, err);
			return 0;
		}
		if (path == "/" && this->doc_root.empty())
		{
			this->send_response(client, 200, "text/plain; charset=utf-8",
				"iwant http server\n", method == "HEAD", false, err);
			return 0;
		}
		if (!this->doc_root.empty() && (method == "GET" || method == "HEAD"))
		{
			string decoded;
			string file_path;
			string body;
			long long size = 0;
			string decode_err;

			if (0 != CuriCodec::decode(path, decoded, false, &decode_err) ||
				decoded.find('\0') != string::npos || decoded.find('\\') != string::npos ||
				decoded.find("..") != string::npos)
			{
				this->send_response(client, 403, "text/plain; charset=utf-8",
					"403 Forbidden\n", method == "HEAD", false, err);
				return 0;
			}
			while (!decoded.empty() && decoded[0] == '/') decoded.erase(0, 1);
			if (decoded.empty()) decoded = "index.html";
			file_path = this->doc_root;
			if (!file_path.empty() && file_path[file_path.size() - 1] != '/' &&
				file_path[file_path.size() - 1] != '\\')
			{
				file_path += "/";
			}
			file_path += decoded;
			if (!http_is_regular_file(file_path, &size) || size < 0 || size > 16 * 1024 * 1024)
			{
				this->send_response(client, 404, "text/plain; charset=utf-8",
					"404 Not Found\n", method == "HEAD", false, err);
				return 0;
			}
			if (0 != http_read_file(file_path, body, 16 * 1024 * 1024))
			{
				this->send_response(client, 500, "text/plain; charset=utf-8",
					"500 Internal Server Error\n", method == "HEAD", false, err);
				return 0;
			}
			this->send_response(client, 200, mime_type(file_path), body,
				method == "HEAD", false, err);
			return 0;
		}
		if (path == "/" && !this->doc_root.empty())
		{
			this->send_response(client, 404, "text/plain; charset=utf-8",
				"404 Not Found\n", method == "HEAD", false, err);
			return 0;
		}
		this->send_response(client, 404, "text/plain; charset=utf-8",
			"404 Not Found\n", method == "HEAD", false, err);
		return 0;
	}

	int ChttpServer::serve(string *err)
	{
		CnetStream listener;
		int served = 0;

		if (0 != listener.listen_tcp(this->bind_host, this->port, 16, err)) return -1;
		this->port = listener.local_port();
		printf("listening=http://%s:%d/ root=%s\n",
			this->bind_host.empty() ? "0.0.0.0" : this->bind_host.c_str(),
			this->port, this->doc_root.empty() ? "(builtin)" : this->doc_root.c_str());
		fflush(stdout);
		while (this->max_requests <= 0 || served < this->max_requests)
		{
			CnetStream client;
			string local_err;

			if (0 != listener.accept_tcp(&client, this->accept_timeout_ms, &local_err))
			{
				if (err) *err = local_err;
				if (this->max_requests == 0) continue;
				return -1;
			}
			this->handle(client, client.peer_ip_, &local_err);
			client.close();
			served++;
		}
		listener.close();
		return 0;
	}

} // namespace n_http
