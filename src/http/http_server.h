#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include "socket/socket.h"

#include "object/object.h"
#include "http_message.h"
#include "socket/socket_stream.h"

#include <string>

namespace n_http {

	// Small HTTP/1.1 server used by tests and by `http serve`.  It is a
	// single-threaded, one-connection-at-a-time server; HTTPS server-side is
	// deliberately not implemented (see doc/net-class/03-http.md).
	class ChttpServer : public Object
	{
	public:
		string bind_host;
		string doc_root;
		int port;
		int max_requests;       // 1 = --once, 0 = unlimited
		int accept_timeout_ms;
		bool verbose;

	public:
		ChttpServer();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int serve(string *err = nullptr);
		int handle(CnetStream &client, const string &peer, string *err = nullptr);
		int send_response(CnetStream &client, int status, const string &content_type,
			const string &body, bool head, bool chunked, string *err = nullptr,
			const string &extra_headers = string());

		static string mime_type(const string &path);
	};

} // namespace n_http
using namespace n_http;

#endif // HTTP_SERVER_H
