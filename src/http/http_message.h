#ifndef HTTP_MESSAGE_H
#define HTTP_MESSAGE_H

#include "object/object.h"

#include <string>
#include <utility>
#include <vector>

namespace n_http {

	enum class HttpMessageType
	{
		none = 0,
		request,
		response,
	};

	// RFC 7230 message model: start line, ordered header fields (duplicates
	// preserved), optional body.  Header names are case-insensitive on lookup.
	class ChttpMessage : public Object
	{
	public:
		int type;              // HttpMessageType
		string method;         // request
		string target;         // request-target
		string version;        // HTTP/1.0 or HTTP/1.1
		int status;            // response
		string reason;         // response
		std::vector<std::pair<string, string> > headers;
		string body;
		bool chunked;

	public:
		ChttpMessage();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;
		void clear_all();

		int add_header(const string &name, const string &value);
		int set_header(const string &name, const string &value);
		bool has_header(const string &name) const;
		string header(const string &name) const;
		std::vector<string> header_values(const string &name) const;
		int remove_header(const string &name);
		bool is_chunked() const;
		bool connection_close() const;
		int content_length(long long *out) const;
		string status_line() const;
		string header_block() const;
		string serialize_head() const;

		static string lower(const string &s);
		static string trim_ows(const string &s);
		static bool valid_header_name(const string &name);
		static bool valid_header_value(const string &value);
		static string status_reason(int code);
		static string date_now();
		static bool is_token(const string &s);
	};

} // namespace n_http
using namespace n_http;

#endif // HTTP_MESSAGE_H
