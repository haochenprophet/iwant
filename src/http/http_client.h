#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include "socket/socket.h"

#include "object/object.h"
#include "http_message.h"

#include <string>
#include <utility>
#include <vector>

namespace n_http {

	class ChttpClient : public Object
	{
	public:
		int timeout_ms;
		int max_redirects;
		bool insecure;
		bool verbose;
		string user_agent;

	public:
		ChttpClient();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		// One HTTP transaction, no redirect handling.
		int fetch_once(const string &method, const string &url, const string &body,
			const std::vector<std::pair<string, string> > &headers,
			ChttpMessage &response, string *err = nullptr);

		// Full fetch: follows 301/302/303/307/308, strips Authorization on a
		// cross-origin redirect, and switches to GET where RFC 7231 requires it.
		int fetch(const string &method, const string &url, const string &body,
			const std::vector<std::pair<string, string> > &headers,
			ChttpMessage &response, string *err = nullptr);

	private:
		static bool has_name(const std::vector<std::pair<string, string> > &headers,
			const string &name);
		static void remove_name(std::vector<std::pair<string, string> > &headers,
			const string &name);
	};

} // namespace n_http
using namespace n_http;

#endif // HTTP_CLIENT_H
